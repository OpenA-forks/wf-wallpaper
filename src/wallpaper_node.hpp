// wallpaper_node.hpp
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"
#include "wallpaper_texture.hpp"

class wf::wallpaper::node_t : public wf::scene::node_t
{
	// Ping-pong for a fade: _prev — what was there, _cur — what we’re showing
	std::shared_ptr<texture_t> _prev, _cur;

	wf::wl_timer<false> _timer;
	wf::animation::simple_animation_t _fade;
	wf::output_t *_out;

	wf::color_t _color = {0.1, 0.1, 0.1, 1.0};
	enum sizing _fill  = fill;
	signed int _dur_ms = 500;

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
	void next_frame(std::shared_ptr<image_t> img)
	{
		if (_cur && _cur->source() == img) {
			wf::scene::damage_node(shared_from_this(), get_bounding_box());
			return;
		}
		_prev = std::exchange(_cur, std::make_shared<texture_t>());
		_cur->upload(std::move(img));
		_fade.animate(0.0, 1.0);
		fade_loop();
	}
	// nothing to update, only fading.
	void drop_frame() {
		if (!_cur) {
			wf::scene::damage_node(shared_from_this(), get_bounding_box());
			return;
		}
		_prev = std::exchange(_cur, nullptr);
		_fade.animate(0.0, 1.0);
		fade_loop();
	}

	// Style (color/scale) — lightweight fields, updated without page reloads
	void set_color_and_fill(wf::color_t c, sizing m, int d) {
		_color = c; _fill = m; _dur_ms = d;
	}
	void fade_loop()
	{
		wf::scene::damage_node(shared_from_this(), get_bounding_box());
		if (_fade.running())
			_timer.set_timeout(16, [this] { fade_loop(); });
	}
	void render_frame(const wf::render_target_t& fb, const wf::region_t& region)
	{
		OpenGL::render_begin(fb);
		for (const auto& box : region) {
			fb.logic_scissor(wlr_box_from_pixman_box(box));
			// Background at all times: there might be no frame,
			// and the image may have transparency or may not cover the entire area when in 'fit' mode
			OpenGL::render_rectangle(fb.geometry, _color,
				fb.get_orthographic_projection());
			// get fade to alpha steps
			double t = _fade.running() ? _fade.progress() : 1.0;
			if (_prev) _prev->draw(fb, _fill, 1.0 - t);
			if (_cur)  _cur ->draw(fb, _fill, t);
		}
		OpenGL::render_end();
	}

private:

	class render_instance_t : public wf::scene::simple_render_instance_t<node_t>
	{
	public: using simple_render_instance_t<node_t>::simple_render_instance_t;

		// The only point where the renderer instance goes
		void render(const wf::render_target_t& target, const wf::region_t& region) override {
			self->render_frame(target, region);
		};
	};
};
