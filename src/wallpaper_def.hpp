/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 OpenA git@github.com:OpenA
 */
#pragma once

#define WAYFIRE_PLUGIN
#define WLR_USE_UNSTABLE

#include <wayfire/core.hpp>
#include <wayfire/output.hpp>
#include <wayfire/opengl.hpp>
#include <wayfire/geometry.hpp>
#include <wayfire/scene.hpp>
#include <wayfire/scene-render.hpp>
#include <wayfire/scene-operations.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/per-output-plugin.hpp>
#include <wayfire/workspace-set.hpp>
#include <wayfire/option-wrapper.hpp>
#include <wayfire/util/duration.hpp>
#include <wayfire/util/log.hpp>
#include <wayfire/config/config-manager.hpp>

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <cstdint>
#include <chrono>

namespace wf::wallpaper
{
	class texture_t;
	class config_t;
	class plugin_t;
	class image_t;
	class node_t;
	class duration_t;

	struct part_pos_t;
	struct cfg_params_t;

	using clock = std::chrono::steady_clock;

	enum ws_status  { init, change, update };
	enum match_item { empty, none, found };
	enum smooth { linear, circle, sigmoid };
	enum sizing { fill, fit, stretch };
};

struct wf::wallpaper::cfg_params_t {
	uint32_t interval; // interval in ms: up to 1193 hours
	uint16_t duration; // fade in ms: up to 65.5 s
	sizing   mode: 3; // up to 8 values
	smooth   anim: 3;
	bool  instant: 1, reverse:1, hook_output:1;
	uint16_t pad : 7; // reserved bits
}; // 8 byte aligned

#define DEFAULT_CFG_PARAMS(_T) _T{0,500,fill,linear,false,false,false,0}

class wf::wallpaper::duration_t
{
	clock::time_point _start{};
public:
	void time_back (int64_t ms) { _start -= std::chrono::milliseconds(ms); }
	bool is_running(int64_t ms) { return elapsed() < ms; }
	auto progress  (int64_t ms) {
		return ms <= 0 ? 1.0 : std::clamp(elapsed() / (double)ms, 0.0, 1.0);
	}
	void restart(clock::time_point t = clock::now()) { _start = t; }
	auto elapsed(clock::time_point t = clock::now()) -> int64_t {
		return std::chrono::duration_cast<std::chrono::milliseconds>(t - _start).count();
	}
};

struct wf::wallpaper::part_pos_t {
	uint16_t index, count;

	template<typename A, typename T>
	int index_of(const A &list, const T &val) const {
		for (int i = 0; i < count; i++)
			if (list[index + i] == val)
				return i;
		return -1;
	}
};
