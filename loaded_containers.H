/*
** Copyright 2022-2024 S. Varshavchik
** See COPYING for distribution information.
*/
#ifndef loaded_containers_h
#define loaded_containers_h

#include "current_containers_infofwd.H"
#include "proc_new_container.H" // IWYU pragma: keep
#include "proc_container.H"
#include "uid_sessionid.H"
#include "container_dependency_info.H"
#include <unordered_map>
#include <functional>
#include <string_view>

/*! This is returned by proc_load_all()

*/
struct loaded_containers {
	/*! All containers in the global config directory...

	... as overridden/masked by the local config directory and the
	override config directory.
	*/
	proc_new_container_set containers;

	/*! All installed and active sessions

	The map key is the session's prefix. INSTALLED_SESSION_PREFIX is used
	for the installed containers that define all containers in a session.

	proc_load_all() returns all_sessions that have an
	INSTALLED_SESSION_PREFIX.

	The name of every container in the map key effectively begins with
	the prefix. A new session is created by taking all the
	INSTALLED_SESSION_PREFIX containers, cloning them under their active
	session prefix, and storing them under the active prefix. Each
	session container's name has its prefix replaced by the active prefix
	string. The newly active sessions are also added to the containers set,
	and their dependencies also have their prefixes replaced.

	*/
	std::unordered_map<uid_sessionid_t, proc_container_set> all_sessions;

	/*! Create a new session

	Take all the INSTALLED_SESSION_PREFIX containers, clone them using
	the active session prefix, which should be "<userid>/<number>",
	and store them under the active prefix.

	Each session container's name has its prefix replaced by the active
	prefix string.

	The newly active sessions are also added to the containers set,
	and their dependencies also have their prefixes replaced.

	The error callback gets invoked with the full name of a new session
	that failed to be created. Otherwise you can find the new session
	under the active session prefix in the all_sessions map.
	*/

	bool create_new_session(
		const active_session_t &active_session,
		const std::function<void (
			const std::string_view &container_name,
			const std::string_view &error_message
		)> &error);

	/*! Recreate new sessions from installed sessions

	This is called by the daemons after a restart, to recreate the new
	active sessions that existed before the restart.
	*/

	void recreate_new_sessions_from_installed(
		const current_containers_info &installed_containers,
		container_install_t mode,
		const std::function<void (
			const std::string_view &name,
			const std::string_view &message
		)> &callback);

	/*! Transient intermediate result that bridges container loading/parsing
	 * (which produces `loaded_containers` — a flat set of container
	 * definitions) and container execution (which uses `containers` +
	 * `all_dependency_info` — the runtime state and dependency graph).
	 *
	 * It ensures the transition from one set of loaded containers to another
	 * is atomic: all new state is computed first, then swapped into place in
	 * a single step during `containers_install.C::install()`.
	 *
	 * `new_current_containers` — the new universe of containers keyed by
	 * their `proc_container*`, each paired with an initial runtime state
	 * (`state_stopped`). During install, existing running states are merged
	 * in for containers that survived from the previous pass, and removed
	 * containers are marked for cleanup.
	 *
	 * `new_all_dependency_info` — the fully computed transitive dependency
	 * graph per container, including `all_requires`, `all_required_by`,
	 * `all_starting_first`, `all_stopping_first` (and their reverse
	 * `*_by` variants). This is the wiring used by the init daemon to
	 * determine startup and shutdown order during runlevel transitions.
	 * The `*_by` fields are temporary and stripped during install to
	 * produce the persistent `dependency_info` type.
	 *
	 * `new_runlevel_aliases` — maps runlevel aliases (e.g. `"1"`, `"3"`,
	 * `"default"`) to their corresponding runlevel container, enabling
	 * name resolution when a user requests `switch-to 3` for example.
	 *
	 * `new_alternate_runmodes` — groups of mutually exclusive containers
	 * keyed by group name. The primary group is the system runlevels
	 * (keyed by `system_runlevel`), and other groups are user-defined
	 * alternative sets such as different desktop environments or kernels.
	 * Each group tracks which container is active, who requested it, and
	 * whether a switch is pending or blocked.
	 */
	struct calculated_dependencies {
		current_containers new_current_containers;
		new_all_dependency_info_t new_all_dependency_info;
		std::unordered_map<std::string,
			proc_container> new_runlevel_aliases;
		std::unordered_map<std::string,
				alt_runmode_dependency_info
		> new_alternate_runmodes;
	};

	/*! Core dependency resolution engine.
	 *
	 * Given a set of loaded containers and a runlevel configuration, computes
	 * the complete transitive dependency graph and produces a fully wired-up
	 * `calculated_dependencies` structure.
	 *
	 * The algorithm proceeds in four phases: (1) registers runlevel aliases
	 * and builds the system runlevel alternate group from `runlevel_configuration`;
	 * (2) populates `new_current_containers` with all containers in
	 * `state_stopped` and registers each container's `alternative_group`;
	 * (3) propagates all dependency types (`requires`, `required_by`,
	 * `starting_after`, `starting_before`, `stopping_after`, `stopping_before`)
	 * transitively across all containers in both forward and reverse directions,
	 * creating synthesized placeholder containers for unresolved dependencies;
	 * (4) resolves `requires_first` ordering constraints by removing
	 * `requires_first` targets and their transitive dependencies from
	 * `all_requires`, then recording that remaining requirements should start
	 * before and stop after the `requires_first` targets.
	 *
	 * The `runlevel_configuration` parameter controls which runlevel aliases
	 * are registered and which containers belong to the system runlevel group;
	 * it does not filter which containers participate in dependency computation.
	 */
	calculated_dependencies calculate_container_dependencies(
		const runlevels &runlevel_configuration
	);

	/*! Sentinel key identifying the system-level runlevel group within
	 * Vera's alternate runmode system. Value is `"system/runlevel"`.
	 *
	 * Used as the distinguished key in the `alternate_runmodes` map for
	 * the global system runlevel (as opposed to other alternate runmode
	 * groups like display managers). Also serves as the default group
	 * for `hold` and `release` commands issued without an explicit group.
	 * Reserved: containers declaring `alternative_group = "system/runlevel"`
	 * are rejected with a log warning.
	 */
	static const char system_runlevel[];
};

#endif
