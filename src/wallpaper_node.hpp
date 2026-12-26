/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 OpenA git@github.com:OpenA
 */
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"
#include "wallpaper_texture.hpp"

class wf::wallpaper::node_t : public wf::scene::node_t
{
	std::shared_ptr<image_t> _shown;

	wf::wl_timer<false> _timer, _slide;
	cfg_params_t  _cfg;
	wf::output_t *_out;

	wf::color_t _color = {0.1, 0.1, 0.1, 1.0};
	duration_t  _fade;
	texture_t   _ctex;

public:
	node_t(wf::output_t *out) :
		wf::scene::node_t(false),
		DEFAULT_CFG_PARAMS(_cfg),
		_out (out)
	{}
	wf::signal::connection_t<wf::workspace_changed_signal> on_ws_changed;

	std::string get_output_name() const {
		return _out->to_string();
	}
	int workspace_count() {
		auto grid = _out->wset()->get_workspace_grid_size();
		return grid.width * grid.height;
	}
	int current_index() {
		auto ws   = _out->wset()->get_current_workspace();
		auto grid = _out->wset()->get_workspace_grid_size();
		return ws.x + grid.width * ws.y;
	}
	std::string stringify() const override { return "wallpaper"; }

	wf::geometry_t get_bounding_box() override {
		return _out->get_relative_geometry();
	}

	void gen_render_instances(
		std::vector<wf::scene::render_instance_uptr>& insts,
		wf::scene::damage_callback push_damage, wf::output_t *out) override
	{
		insts.push_back( std::make_unique<render_instance_t>(this, push_damage, out));
	}
	// image change + fade
	void next_frame(const std::shared_ptr<image_t> &img)
	{
		bool fade_loop = _cfg.duration > 0;
		if(!_ctex.has_content() || _shown != img) {
			_ctex.upload(img, fade_loop);
			_shown = img;
			if ( fade_loop )
				_fade.restart();
		} else
			fade_loop = false;
		damage_self(fade_loop);
	}
	// nothing to update, only fading.
	void drop_frame() {
		if (_ctex.has_content()) {
			_ctex.pop_content();
			if (_cfg.duration > 0)
				_fade.restart();
		}
		damage_self(_cfg.duration > 0);
	}

	// Style (color/scale) — lightweight fields, updated without page reloads
	void set_color_and_fill(wf::color_t c, cfg_params_t o) {
		_color = c; _cfg = o;
	}
	// Slideshow timer
	std::function<void()> on_timeout;

	void slideshow_stop ()            { _slide.disconnect(); }
	void slideshow_start(uint32_t ms) { _slide.set_timeout(ms, on_timeout); }

private:
	void damage_self(bool fade_loop = false)
	{
		wf::scene::damage_node(shared_from_this(), get_bounding_box());
		if (fade_loop)
			_timer.set_timeout(16, [this] { damage_self(_fade.is_running(_cfg.duration)); });
	}
	void render_frame(const wf::scene::render_instruction_t &in)
	{
		in.pass->add_rect(_color, in.target, get_bounding_box(), in.damage);

		double t = _fade.progress(_cfg.duration);

		switch(_cfg.anim) {
		  case smooth::linear : t = wf::animation::smoothing::linear (t); break;
		  case smooth::circle : t = wf::animation::smoothing::circle (t); break;
		  case smooth::sigmoid: t = wf::animation::smoothing::sigmoid(t); break;
		}
		_ctex.draw(in, _cfg.mode, t);
	}

	class render_instance_t : public wf::scene::simple_render_instance_t<node_t>
	{
	public: using simple_render_instance_t<node_t>::simple_render_instance_t;

		// The only point where the renderer instance goes
		void render(const wf::scene::render_instruction_t &inst) override {
			self->render_frame(inst);
		};
	};
};
