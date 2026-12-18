// wayfire_wallpaper.cpp

#define WAYFIRE_PLUGIN

#include "wallpaper_def.hpp"
#include "wallpaper_node.hpp"
#include "wallpaper_image.hpp"
#include "wallpaper_config.hpp"


class wf::wallpaper::plugin_t : public wf::per_output_plugin_instance_t
{
	// keep-alive images for all active workspaces (decoded data for instant switching)
	// The image_t::_cache, which uses weak_ptrs, will not discard them as long as a strong_ptr exists here.
	std::vector<std::shared_ptr<image_t>> _wksp;
	std::vector  <config_t> _cfgs; // list of user workspace configs
	std::shared_ptr<node_t> _node; // second owner: the stage — the first
	wf::wl_timer<false>     _timr; // slideshow timer
	// callback handlers
	wf::signal::connection_t<wf::workspace_changed_signal> on_ws_changed;
	wf::signal::connection_t<wf::reload_config_signal>     on_reload;
	// default config stub
	config_t _default;
public:

	plugin_t() : _default("wallpaper") {};

	void init() override {
		_node = std::make_shared<node_t>(output);

		wf::scene::readd_front(
			output->node_for_layer(wf::scene::layer::BACKGROUND), _node);

		on_reload     = [this](auto) { reload_config(); };
		on_ws_changed = [this](auto) { apply_ws_style(true); };

		reload_config();

		output->wset()->connect(&on_ws_changed);
		wf::get_core().connect(&on_reload);
	}
	void fini() override {
		wf::scene::remove_child(_node);
		_node = nullptr;
	}
	int workspace_count() const {
		auto grid = output->wset()->get_workspace_grid_size();
		return grid.width * grid.height;
	}
	int current_index() const {
		auto ws   = output->wset()->get_current_workspace();
		auto grid = output->wset()->get_workspace_grid_size();
		return ws.x + grid.width * ws.y;
	}

private:
	void reload_config()
	{ // Slideshow timers are tied to configs — we disable them before recreation.
		_timr.disconnect();
		// The num of workspaces may be changed - let's shrink/expand vector for the new grid.
		_wksp.resize(workspace_count());
		_cfgs.clear(); // full clearing of old configs

		auto &config = *wf::get_core().config;
		// 1. Recreate the list of sections from scratch:
		// value snapshots must capture file edits;
		// incremental tracking is counterproductive here
		for(auto &sec : config.get_all_sections()) {
			auto name = sec->get_name();
			if (name.compare(0, 10, "wallpaper:") == 0) {
				auto &conf = _cfgs.emplace_back(name);
				conf.read_specificitys();
			}
		}
		// 2. Order: specific entries first, with wildcards acting as a fallback;
		// `stable_sort` preserves the order of sections when specificity is equal,
		// ensuring that the choice of table owner is deterministic.
		std::stable_sort(_cfgs.begin(), _cfgs.end(), [](auto &a, auto &b) {
			return a.specificity() > b.specificity();
		});
		// 3. Finish: reading the images list and styling from the config.
		for(auto &conf : _cfgs) {
			conf.read_appearance();
		}
		// 4. Slideshow start timestamp: one per section; all its tables are synchronized
		_default.read_appearance();
		for(auto &conf : _cfgs) {
			conf.reset_time();
		}
		apply_ws_style(true);
	}
	// The style (color/scale) is tied to the current workspace configuration.
	void apply_ws_style(bool instant = false)
	{
		_timr.disconnect();

		int  index = current_index();
		auto &conf = config_for(index);
		auto param = conf.get_params();
		if (instant && _default.is_instant())
			param.duration = 0;
		_node->set_color_and_fill(conf.get_color(), param);

		bool shown = false;
		for (int i = 0; i < conf.imgs_count(); i++)
		{
			auto el_ms = conf.time_stamp();
			if (auto img = image_t::load(conf.img_at(el_ms))) {
				_wksp[index] = img;
				_node->next_frame(img);
				shown = true;
				break;
			}
			conf.skip_image(); // frame unavailable — phase shifting, trying the next one
		}
		if (!shown) {
			_wksp[index].reset();
			_node->drop_frame(); // the entire gallery is unavailable — bg color
		}
		if (uint32_t rem = conf.remain_to_next(conf.time_stamp()))
			_timr.set_timeout(rem, [this] { apply_ws_style(); });
		LOGD("[wallpaper] ival=", param.interval, " duration=", param.duration, " shown=", shown);
	}
	auto config_for(int idx) -> config_t& {
		for (auto &conf : _cfgs) { // the list is already sorted by specificity
			if (conf.matches_output(output->to_string()) &&
				conf.matches_workspace(idx))
				return conf;
		}
		return _default;
	}
};

DECLARE_WAYFIRE_PLUGIN(wf::per_output_plugin_t<wf::wallpaper::plugin_t>);
