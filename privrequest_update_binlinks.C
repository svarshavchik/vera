/*
** Copyright 2026 S. Varshavchik
** See COPYING for distribution information.
*/
#include "config.h"
#include "log.H"
#include "privrequest.H"
#include <array>
#include <cstring>
#include <filesystem>
#include <string_view>

namespace {

enum class binlink_dir { sbindir, libdir, pamexecdir };

struct binlink_entry {
	binlink_dir dir;
	const char* base;
	const char* c_suffix;
	const char* i_suffix;
};

constexpr std::array<binlink_entry, 5> binlinks = {
	{
		{binlink_dir::sbindir, "vera", "", "-inst"},
		{binlink_dir::sbindir, "vlad", "", "-inst"},
		{binlink_dir::libdir, "libpam_vera", ".so", ".inst"},
		{binlink_dir::libdir, "libvera", ".so", ".inst"},
		{binlink_dir::pamexecdir, "pam_vera", ".so", ".inst"},
	}
};

}

void update_binlinks(
	std::string_view sbindir,
	std::string libdir,
	std::string pamexecdir)
{
	for (auto& e : binlinks)
	{
		std::string d;
		switch (e.dir)
		{
		case binlink_dir::sbindir:
			d.append(sbindir.data(), sbindir.size());
			break;
		case binlink_dir::libdir:
			d.append(libdir.data(), libdir.size());
			break;
		case binlink_dir::pamexecdir:
			d.append(pamexecdir.data(), pamexecdir.size());
			break;
		}

		std::string c;
		c.reserve(d.size() + 1 + std::strlen(e.base) + std::strlen(e.c_suffix) + 1);
		c.append(d.data(), d.size());
		c += '/';
		c += e.base;

		std::string i;
		i.reserve(c.size() + std::strlen(e.i_suffix));
		i.append(c);

		c += e.c_suffix;
		i += e.i_suffix;

		std::error_code ec;

		if (!std::filesystem::exists(i, ec))
		{
			if (ec)
			{
				log_message(
					"update_binlinks: exists(" + i
					+ ") failed: " + ec.message()
				);
			}
			continue;
		}

		if (std::filesystem::equivalent(i, c, ec))
		{
			continue;
		} else
		{
			if (ec)
			{
				log_message(
					"update_binlinks: equivalent(" + i
					+ ", " + c + ") failed: " + ec.message()
				);
			}
		}

		std::string t = c;
		t += ".tmp";

		std::filesystem::remove(t, ec);

		std::filesystem::create_hard_link(i, t, ec);
		if (ec)
		{
			log_message(
				"update_binlinks: create_hard_link(" + i
				+ ", " + t + ") failed: " + ec.message()
			);
			continue;
		}

		std::filesystem::rename(t, c, ec);
		if (ec)
		{
			std::filesystem::remove(t, ec);
			log_message(
				"update_binlinks: rename(" + t
				+ ", " + c + ") failed: " + ec.message()
			);
		}
	}
}
