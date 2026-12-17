// wallpaper_node.hpp
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"
#include "wallpaper_texture.hpp"

class wf::wallpaper::node_t : public wf::scene::node_t
{
	std::shared_ptr<image_t> _shown;

	wf::wl_timer<false> _timer;
	wf::animation::simple_animation_t _fade;
	wf::output_t *_out;

	wf::color_t _color = {0.1, 0.1, 0.1, 1.0};
	enum sizing _fill  = fill;
	texture_t   _ctex;

public:
	node_t(wf::output_t *out) :
		wf::scene::node_t(false),
		_fade(wf::create_option<int>(500), wf::animation::smoothing::linear),
		_out (out)
	{}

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
	void next_frame(const std::shared_ptr<image_t> &img, int fade_duration = 0)
	{
		bool fade_loop = fade_duration > 0;
		if(!_ctex.has_content() || _shown != img) {
			_ctex.upload(img, fade_loop);
			_shown = img;
			if ( fade_loop )
				_fade.animate(0.0, 1.0);
		} else
			fade_loop = false;
		damage_self(fade_loop);
	}
	// nothing to update, only fading.
	void drop_frame(int fade_duration = 0) {
		if (_ctex.has_content()) {
			_ctex.pop_content();
			if ( fade_duration > 0 )
				_fade.animate(0.0, 1.0);
		}
		damage_self(fade_duration > 0);
	}

	// Style (color/scale) — lightweight fields, updated without page reloads
	void set_color_and_fill(wf::color_t c, sizing m) {
		_color = c; _fill = m;
	}
	void damage_self(bool fade_loop = false)
	{
		wf::scene::damage_node(shared_from_this(), get_bounding_box());
		if (fade_loop)
			_timer.set_timeout(16, [this] { damage_self(_fade.running()); });
	}
	void render_frame(const wf::scene::render_instruction_t &in)
	{
		in.pass->add_rect(_color, in.target, get_bounding_box(), in.damage);

		double t = _fade.running() ? _fade.progress() : 1.0;
		// not loaded, download failed, or invisible — do not draw anything
		if (t > 0.0)
			_ctex.draw(in, _fill, t);
	}

private:

	class render_instance_t : public wf::scene::simple_render_instance_t<node_t>
	{
	public: using simple_render_instance_t<node_t>::simple_render_instance_t;

		// The only point where the renderer instance goes
		void render(const wf::scene::render_instruction_t &inst) override {
			self->render_frame(inst);
		};
	};
};
