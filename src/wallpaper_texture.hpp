/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 OpenA git@github.com:OpenA
 */
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"

class wf::wallpaper::texture_t
{
	// Ping-pong for a fade: _prev — what was there, _cur — what we’re showing
	std::shared_ptr<wf::texture_t> _prev, _cur;;
public:
	auto width () const { return _cur ? _cur->get_width()  : 0; }
	auto height() const { return _cur ? _cur->get_height() : 0; }

	bool has_content() const { return !!_cur; }
	void pop_content() {
		_prev = std::move(_cur);
		_cur  = nullptr;
	}
	// Loads/reloads content from the source
	void upload(const std::shared_ptr<image_t> &img, bool with_fade = false) {
		auto iw = img->width();
		auto ih = img->height();
		auto buf = img->buffer();

		pop_content(); // cur -> prev
		if (!with_fade)
			pop_content(); // prev -> null

		if ( iw != 0 && ih != 0 ) {
#ifdef IMAGE_USE_WLR_BUFFER
			auto tex = wlr_texture_from_buffer(wf::get_core().renderer, buf);
			_cur = wf::texture_t::from_buffer(buf, tex);
#else
			auto tex = wlr_texture_from_pixels(wf::get_core().renderer,
				img->format(), iw * 4, iw, ih, buf);
			_cur = wf::texture_t::from_texture(tex);
#endif
		}
		LOGD("texture uploaded ", iw, "x", ih, (_cur ? " DONE" : " FAIL"));
	}

	void draw(const wf::scene::render_instruction_t &in, sizing mode, double step = 1.0)
	{
		auto &at = in.target;
		auto &dm = in.damage;
		auto  fb = at.geometry;

		// not loaded, download failed, or invisible — do not draw anything
		if (_prev && step < 1.0) {
			auto box = box_sizing(fb, _prev->get_width(), _prev->get_height(), mode);
			in.pass->add_texture(_prev, at, box, dm, 1.0 - step);
		}
		if (_cur && step > 0.0) {
			auto box = box_sizing(fb, _cur->get_width(), _cur->get_height(), mode);
			in.pass->add_texture(_cur, at, box, dm, step);
		}
	}

	static wf::geometry_t box_sizing(wf::geometry_t box, int iw, int ih, sizing mode)
	{
		int aw = box.width, ah = box.height;

		if (mode == sizing::stretch || (iw == aw && ih == ah))
			return box;

		double sw = (double)aw / iw;
		double sh = (double)ah / ih;
		double sc = mode == sizing::fill ? std::max(sw, sh) : std::min(sw, sh);

		box.x += (aw - (box.width  = (int)std::round(iw * sc))) / 2;
		box.y += (ah - (box.height = (int)std::round(ih * sc))) / 2;

		return box;
	}
};
