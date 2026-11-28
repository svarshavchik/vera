/*
** Copyright 2022 S. Varshavchik
** See COPYING for distribution information.
*/
#include "config.h"
#include "configdirs.h"
#include "container_dependency_info.H"
#include "log.H"
#include "messages.H"
#include "proc_container.H"

void alt_runmode_dependency_info::request_switch(
	const proc_container &pc,
	const external_filedesc &requester_arg
)
{
	upcoming=pc;
	requester=requester_arg;
}

void alt_runmode_dependency_info::reloaded(
	const alt_runmode_dependency_info &existing
)
{
	/////////////////////////////////////////////////////////////
	//
	// Update the new_runlevel objects to
	// reference the reloaded container objects.

	upcoming=existing.upcoming;

	if (upcoming)
	{
		auto iter=containers.find(upcoming->name);

		if (iter == containers.end())
		{
			log_message(_("Removed new alternative!"));
			upcoming=nullptr;
		}
		else
		{
			upcoming=*iter;
		}
	}
}
