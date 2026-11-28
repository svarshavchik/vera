/*
** Copyright 2022 S. Varshavchik
** See COPYING for distribution information.
*/
#include "config.h"
#include "configdirs.h"
#include "container_dependency_info.H"
#include "current_containers_info.H"
#include "log.H"
#include "messages.H"
#include "proc_container.H"
#include "proc_container_runner.H"
#include "proc_container_timer.H"
#include "proc_loader.H"
#include "vvconfigdirs.H"
#include <fcntl.h>
#include <limits.h>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>

void current_containers_infoObj::load(
	loaded_containers lc,
	container_install_t mode
)
{
	for (auto &[name, runlevel] : runlevel_configuration)
	{
		// If someone was foolish enough to hijack the internal
		// RUNLEVEL_PREFIX, quietly get rid of it, and replace it
		// with our own.

		std::string prefixed_name;

		prefixed_name.reserve(sizeof(RUNLEVEL_PREFIX)-1+name.size());
		prefixed_name += RUNLEVEL_PREFIX;
		prefixed_name += name;

		auto fool=lc.containers.find(prefixed_name);

		if (fool != lc.containers.end())
			lc.containers.erase(fool);

		if (!is_pid_1())
			continue; // Session managers don't have runlevels

		auto runlevel_container=
			*lc.containers.insert(
				std::make_shared<proc_new_containerObj>(
					prefixed_name
				)).first;

		// What goes into the RUNLEVEL environment variable gets
		// kept in the description.
		runlevel_container->new_container->meta->description=name;

		for (auto &alias:runlevel.aliases)
		{
			if (alias.size() == 1 &&
			    alias[0] >= '0' && alias[0] <= '9')
			{
				runlevel_container->new_container->meta
					->description=alias;
			}
		}

		runlevel_container->new_container->meta->type=
			proc_container_type::runlevel;
	}

	currently_loaded_containers=std::move(lc);

	install(mode);
}

void current_containers_infoObj::install(
	container_install_t mode
)
{
	// Augment currently_loaded_containers with dynamic containers for
	// all active sessions.

	auto lc=currently_loaded_containers;

	lc.recreate_new_sessions_from_installed(
		shared_from_this(),
		mode,
		[&]
		(const auto &container_name,
		 const auto &message)
		{
			std::string msg;

			msg += "sessions: ";
			msg += container_name;
			msg += ": ";
			msg += message;
			log_message(msg);
		});

	auto calc_deps = lc.calculate_container_dependencies(
		runlevel_configuration
	);

	// We now take the existing containers we have, and copy over their
	// current running state.

	std::vector<proc_container> to_remove;

	for (auto b=containers.begin(), e=containers.end(); b != e; ++b)
	{
		auto iter=calc_deps.new_current_containers.find(b->first);

		if (iter != calc_deps.new_current_containers.end())
		{
			// Still exists, preserve the running state,
			// but clear the autoremove flag.
			iter->second=std::move(b->second);
			iter->second.autoremove=false;

			// Edge case: we removed a container but it's now
			// a synthesized dependency. Kill it.

			bool remove_this_container=false;

			switch (iter->first->meta->type) {
			case proc_container_type::loaded:
			case proc_container_type::runlevel:
				break;
			case proc_container_type::synthesized:
				remove_this_container=true;
			}

			if (remove_this_container)
				to_remove.push_back(iter->first);
			else switch(kind(mode)) {
			case container_install_kind::initial:
				break;

			case container_install_kind::new_session:
				break;

			case container_install_kind::update:
				// Log changes to the container.
				//
				// required-by changes do not need to be
				// logged by themselves, since they're always
				// tied to "requires".
				iter->first->compare_and_log(b->first);

				compare_and_log(
					b->first,
					calc_deps.new_all_dependency_info,
					&dependency_info::all_requires,
					": required dependencies changed");
				compare_and_log(
					b->first,
					calc_deps.new_all_dependency_info,
					&dependency_info::all_starting_first,
					": starting dependencies changes");
				compare_and_log(
					b->first, calc_deps.new_all_dependency_info,
					&dependency_info::all_stopping_first,
					": stopping dependencies changes");
				break;
			}
			continue;
		}

		// If the existing container is stopped, nothing needs to
		// be done.
		if (std::holds_alternative<state_stopped>(b->second.state))
		{
			log_message(b->first->name + _(": removed"));
			continue;
		}
		b->second.autoremove=true;

		// This is getting added after all the dependency work.
		// As such, any containers with the autoremove flag get
		// added without any dependenies, guaranteed.

		calc_deps.new_current_containers.emplace(
			b->first,
			std::move(b->second));

		to_remove.push_back(b->first);
	}

	// Move new_all_dependency_info into prepared_dependency_info

	// Move the containers and the dependency info, installing them.

	all_dependency_info_t prepared_dependency_info;

	for (auto &[pc,info] : calc_deps.new_all_dependency_info)
		prepared_dependency_info.emplace(pc, std::move(info));

	// Make sure all the new current containers know their container
	// objects, we just rebuilt them.
	for (auto &[pc, info] : calc_deps.new_current_containers)
		info.updated(pc);

	// We are about to replace current_containers with
	// new_current_containers. Runners and timers maintain weak references
	// to the container objects, and they need to get updated to reflect
	// the new container objects.
	update_timer_containers(calc_deps.new_current_containers);
	update_runner_containers(calc_deps.new_current_containers);

	// And now we can install the new ones
	containers=std::move(calc_deps.new_current_containers);
	all_dependency_info=std::move(prepared_dependency_info);

	// Update the currently active runlevel.

	std::string active;

	if (active_runlevel)
		active=active_runlevel->name;

	active_runlevel={};

	if (!active.empty())
	{
		auto iter=containers.find(active);

		if (iter != containers.end())
			active_runlevel=iter->first;
	}

	for (auto &[name, existing] : alternate_runmodes)
	{
		auto iter=calc_deps.new_alternate_runmodes.find(name);

		if (iter == calc_deps.new_alternate_runmodes.end())
			continue;

		iter->second.reloaded(existing);
	}

	alternate_runmodes=std::move(calc_deps.new_alternate_runmodes);
	runlevel_aliases=std::move(calc_deps.new_runlevel_aliases);

	// Figure out what to do with the ones that are no longer defined.

	for (auto &c:to_remove)
	{
		auto iter=containers.find(c);

		if (iter == containers.end())
			continue;

		if (std::holds_alternative<state_stopped>(iter->second.state))
			continue;

		log_message(c->name + _(": removing"));

		do_remove(iter, true);
	}

	// If we restored container states after a re-exec, finalize the
	// restoral.

	auto me=shared_from_this();

	find_start_or_stop_to_do();

	// Race condition. When re-execing, pick up any child processes that
	// managed to zombify themselves while we were re-execing.

	if (kind(mode) == container_install_kind::initial)
	{
		int wstatus;
		pid_t p;

		while ((p=waitpid(-1, &wstatus, WNOHANG)) > 0)
		{
			runner_finished(p, wstatus);
		}
	}
}
