// wallpaper_def.hpp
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
#include <wayfire/plugins/common/simple-texture.hpp>

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

namespace wf::wallpaper
{
	class texture_t;
	class config_t;
	class plugin_t;
	class image_t;
	class node_t;

	enum sizing { fill, fit, stretch };
};
