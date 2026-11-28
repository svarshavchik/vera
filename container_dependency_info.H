/*
** Copyright 2022 S. Varshavchik
** See COPYING for distribution information.
*/
#ifndef container_dependency_info_h
#define container_dependency_info_h

#include <unordered_map>
#include "proc_containerfwd.H"
#include "external_filedesc.H"

//! All direct and indirect dependencies of a container.

typedef proc_container_set all_dependencies;

//! Dependency information calculated by install()

struct dependency_info {

	//! All process containers this process container requires.
	all_dependencies all_requires;

	//! All process containers that require this container.
	all_dependencies all_required_by;

	//! All process containers that start before this one
	all_dependencies all_starting_first;

	//! All process containers that stop before this one
	all_dependencies all_stopping_first;
};

/*! Additional dependencies used in install()

  Additional dependencies install() tracks, per container, until
  all dependencies get calculated, then these are no longer needed.

  Only dependency_info gets preserved, as part of all_dependency_info.

 */
struct extra_dependency_info : dependency_info {

	//! Reverse dependencies for all_starting_first

	//! This is used during dependency resolution, and then gets
	//! discarded, it is not used ever again.
	all_dependencies all_starting_first_by;

	//! Reverse dependencies for all_stopping_first

	//! This is used during dependency resolution, and then gets
	//! discarded, it is not used ever again.
	all_dependencies all_stopping_first_by;

};

//! All dependency information for all process containers

typedef std::unordered_map<proc_container,
			   dependency_info,
			   proc_container_hash,
			   proc_container_equal
			   > all_dependency_info_t;

typedef std::unordered_map<proc_container,
			   extra_dependency_info,
			   proc_container_hash,
			   proc_container_equal
			   > new_all_dependency_info_t;

//! Alternate runmodes, or runlevels

struct alt_runmode_dependency_info {

	//! Which containers are alternatives of each other.

	proc_container_set containers;

	//! Whoever requested the current_runlevel;
	external_filedesc requester;

	//! Next container, when switching alternates
	proc_container upcoming;

	//! Whether switching is held

	std::string switching_holding_reason;

	//! Whether a switch is in progress

	bool in_progress() const
	{
		return upcoming || requester;
	}

	//! Request a switch

	//! alternate_runmode_check_switch() gets called to process it.

	void request_switch(const proc_container &pc,
			    const external_filedesc &requester);

	//! After a container reload

	//! The containers were reloaded, after an update or a reinstall
	//! so refresh the active and custom.
	void reloaded(const alt_runmode_dependency_info &existing);
};

#endif
