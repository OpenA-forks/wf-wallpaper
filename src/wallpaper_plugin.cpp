/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 OpenA git@github.com:OpenA
 */

#include "wallpaper_def.hpp"
#include "wallpaper_node.hpp"
#include "wallpaper_image.hpp"
#include "wallpaper_config.hpp"

#include <unordered_set>
#include <unordered_map>

class wf::wallpaper::plugin_t : public wf::plugin_interface_t
{
	// keep-alive images for all active workspaces (decoded data for instant switching)
	// The image_t::_cache, which uses weak_ptrs, will not discard them as long as a strong_ptr exists here.
	std::unordered_map<int, std::shared_ptr<image_t>> _pins;
	std::vector  <config_t> _cfgs; // list of user configs
	std::unordered_map<wf::output_t*, std::shared_ptr<node_t>> _insts;
	// callback handlers
	wf::signal::connection_t<wf::output_added_signal>   on_out_add;
	wf::signal::connection_t<wf::output_removed_signal> on_out_del;
	wf::signal::connection_t<wf::reload_config_signal>  on_cfg_upd;
	// ~~
public:
	auto create_node_for(wf::output_t *out) -> std::shared_ptr<node_t> {
		auto node = std::make_shared<node_t>(out);
		auto nptr = node.get();
		// node in BACKGROUND layer
		wf::scene::readd_front(
			out->node_for_layer(wf::scene::layer::BACKGROUND), node);

		node->on_timeout    = [this,nptr](void) -> void { apply_ws_style(nptr, ws_status::update); };
		node->on_ws_changed = [this,nptr](auto) -> void { apply_ws_style(nptr, ws_status::change); };
		/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/ apply_ws_style(nptr, ws_status::init);
		out->wset()->connect(&node->on_ws_changed);

		return node;
	}
	void init() override {
		auto &out_l = wf::get_core().output_layout;
		// read configs first time
		reload_config();
		// existing outputs at the time the plugin starts
		for (auto *wo : out_l->get_outputs()) {
			_insts[wo] = create_node_for(wo);
		}
		on_cfg_upd = [this](auto) {
			// 1. Slideshow timers are tied to configs — we disable them before recreation.
			for(auto &[wo, node] : _insts)
				node->slideshow_stop();
			// 2. Re-read configs
			reload_config();
			// 3. Apply styles for active outputs->node->workspace
			for(auto &[wo, node] : _insts)
				apply_ws_style(node.get(), ws_status::update);
		};
		on_out_add = [this](auto ev) {
			_insts[ev->output] = create_node_for(ev->output);
		};
		on_out_del = [this](auto ev) {
			_insts.erase(ev->output);
		};
		out_l->connect(&on_out_add);
		out_l->connect(&on_out_del);
		wf::get_core().connect(&on_cfg_upd);
	}
	void fini() override {
		_insts.clear(); // инстансы умрут раньше стора
	}
	void prune_pins(const std::unordered_set<int> &keep)
	{
		for (auto it = _pins.begin(); it != _pins.end();) {
			if (keep.count(it->first))
				it++;
			else // erase returns next valid iterator
				it = _pins.erase(it);
		}
	}

private:
	void reload_config()
	{   // 0. Clearing data stores
		_cfgs.clear(); // full clearing of old configs

		std::unordered_set<int> keep;
		auto &config = *wf::get_core().config;
		// 1. Recreate the list of sections from scratch:
		// value snapshots must capture file edits;
		// incremental tracking is counterproductive here
		for(auto &sec : config.get_all_sections()) {
			auto name = sec->get_name();
			if (name.compare(0, 10, "wallpaper:") == 0) {
				config_t conf;
				if (conf.read_specificitys(name)) {
					conf.read_appearance(name);
					_cfgs.push_back(std::move(conf));
				}
			}
		}
		// 2. Order: specific entries first, with wildcards acting as a fallback;
		// `stable_sort` preserves the order of sections when specificity is equal,
		// ensuring that the choice of table owner is deterministic.
		std::stable_sort(_cfgs.begin(), _cfgs.end(), [](auto &a, auto &b) {
			return a.specificity() > b.specificity();
		});
		// 3. Default — at the end; it fails validation by design (both axes are empty)
		auto &def = _cfgs.emplace_back();
		def.read_appearance("wallpaper");
		keep.reserve(_cfgs.size());
		// 4. Slideshow start timestamp: one per section; all its tables are synchronized
		for(auto &conf : _cfgs) {
			conf.reset_time();
			keep.insert(conf.gallery_id());
		}
		prune_pins(keep);
	}
	// The style (color/scale) is tied to the current workspace configuration.
	void apply_ws_style(node_t *node, ws_status stat) {
		int  wsidx = node->current_index();
		auto &conf = config_for(wsidx, node->get_output_name());
		auto param = conf.get_params();
		switch (stat) {
		case ws_status::init: // Initial render — animation is not always needed.
			param.duration = 0;
			break;
		case ws_status::change: // Workspace changed — handled by instant_switch option
			if (_cfgs.back().has_instant_switch())
				param.duration = 0;
		case ws_status::update: // Slideshow transition via timer — handled by duration option
			break;
		}
		node->set_color_and_fill(conf.get_color(), param);

		bool shown = false;
		for (int i = 0; i < conf.imgs_count(); i++)
		{
			auto el_ms = conf.time_stamp();
			if (auto img = image_t::load(conf.img_at(el_ms))) {
				node->next_frame(img);
				_pins[conf.gallery_id()] = std::move(img);
				shown = true;
				break;
			}
			conf.skip_image(); // frame unavailable — phase shifting, trying the next one
		}
		if (!shown) {
			node->drop_frame(); // the entire gallery is unavailable — bg color
		}
		if (uint32_t rem = conf.remain_to_next(conf.time_stamp()))
			node->slideshow_start(rem); // starting the slideshow timer
		LOGD("[wallpaper] ival=", param.interval, " duration=", param.duration, " shown=", shown);
	}
	auto config_for(int idx, const std::string &out) -> config_t& {
		for (auto &conf : _cfgs) { // the list is already sorted by specificity
			if (conf.match_output(out) && conf.has_workspace(idx))
				return conf;
		}
		return _cfgs.back();
	}
};

DECLARE_WAYFIRE_PLUGIN(wf::wallpaper::plugin_t);
