/*
** Copyright 2022 S. Varshavchik
** See COPYING for distribution information.
*/
#include "config.h"
#include "poller.H"
#include "proc_container.H" // IWYU pragma: keep
#include "proc_container_group.H"
#include <unistd.h>

std::string proc_container_group_data::cgroups_dir() const
{
	return cgroups_dir(container->name);
}

std::string proc_container_group_data::cgroup_events()
{
	return cgroups_dir() + "/cgroup.events";
}

proc_container_group::~proc_container_group()
{
	// Clear the pollers first, before we close the file descriptors.

	stdouterrpoller=polledfd{};
	cgroup_eventsfdhandler=inotify_watch_handler{};

	if (stdouterrpipe[0] >= 0)
		close(stdouterrpipe[0]);

	if (stdouterrpipe[1] >= 0)
		close(stdouterrpipe[1]);
}

proc_container_group::proc_container_group(proc_container_group &&other)
	: proc_container_group{}
{
	operator=(std::move(other));
}

proc_container_group &proc_container_group::operator=(
	proc_container_group &&other
)
{
	auto &a=static_cast<proc_container_group_data &>(*this);
	auto &b=static_cast<proc_container_group_data &>(other);

	auto cpy=std::move(a);
	a=std::move(b);
	b=std::move(cpy);

	return *this;
}
