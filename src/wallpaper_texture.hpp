// wallpaper_config.hpp
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"

extern "C" {
	#include <drm_fourcc.h>
	#include <wlr/render/wlr_texture.h>
}

class wf::wallpaper::texture_t
{
	// Ping-pong for a fade: _prev — what was there, _cur — what we’re showing
	wlr_texture *_prev, *_cur;
public:
	texture_t() { _prev = _cur = nullptr; };
	texture_t(texture_t&&) = default;
	texture_t& operator=(texture_t&&) = default;
	texture_t(const texture_t&) = delete; // wlr_texture cannot be copied

	~texture_t() {
		if (_cur ) { wlr_texture_destroy(_cur ); _cur  = nullptr; }
		if (_prev) { wlr_texture_destroy(_prev); _prev = nullptr; }
	}
	auto width () const { return _cur ? _cur->width  : 0; }
	auto height() const { return _cur ? _cur->height : 0; }

	bool has_content() const { return !!_cur; }
	void pop_content() {
		if (_prev)
			wlr_texture_destroy(_prev);
		_prev = _cur;
		_cur  = nullptr;
	}
	// Loads/reloads content from the source
	void upload(const std::shared_ptr<image_t> &img, bool with_fade = false) {
		auto iw = img->width();
		auto ih = img->height();
		auto pix = img->pixels();
		auto drm = DRM_FORMAT_ABGR8888;

		if (img->format() == image_t::format::BGRA_8)
			drm = DRM_FORMAT_ARGB8888;

		pop_content(); // cur -> prev
		if (!with_fade)
			pop_content(); // prev -> null

		if ( iw != 0 && ih != 0 )
			_cur = wlr_texture_from_pixels(wf::get_core().renderer,
				drm, iw * 4, iw, ih, pix);
		LOGD("texture uploaded ", iw, "x", ih, (_cur ? " DONE" : " FAIL"));
	}

	void draw(const wf::scene::render_instruction_t &in, sizing mode, double step = 1.0)
	{
		auto &at = in.target;
		auto &dm = in.damage;
		auto  fb = at.geometry;

		// not loaded, download failed, or invisible — do not draw anything
		if (_prev && step < 1.0) {
			auto box = box_sizing(fb, _prev->width, _prev->height, mode);
			in.pass->add_texture(wf::texture_t{.texture = _prev}, at, box, dm, 1.0 - step);
		}
		if (_cur && step > 0.0) {
			auto box = box_sizing(fb, _cur->width, _cur->height, mode);
			in.pass->add_texture(wf::texture_t{.texture = _cur}, at, box, dm, step);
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
