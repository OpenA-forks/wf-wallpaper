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
	std::shared_ptr<image_t> _src;
	wlr_texture *_tex = nullptr;
public:
	texture_t() = default;
	texture_t(texture_t&&) = default;
	texture_t& operator=(texture_t&&) = default;
	texture_t(const texture_t&) = delete; // GL-name cannot be copied

	~texture_t() { clear_all(); }

	auto texture() const { return wf::texture_t{.texture = _tex}; }
	auto source() const { return _src; }
	auto width () const { return _tex ? _tex->width  : 0; }
	auto height() const { return _tex ? _tex->height : 0; }
	bool is_visible() const { return _tex && _tex->width != 0 && _tex->height != 0; }

	// Loads/reloads content from the source
	void upload(std::shared_ptr<image_t> img) {
		/*move*/ _src = std::move(img);
		auto iw = _src->width();
		auto ih = _src->height();
		auto pix = _src->pixels();
		auto fmt = _src->format();

		uint32_t drm = (
			fmt == image_t::format::BGRA_8 ? DRM_FORMAT_ARGB8888 : DRM_FORMAT_ABGR8888
		);
		clear_all();

		_tex = wlr_texture_from_pixels(wf::get_core().renderer,
			drm, iw * 4, iw, ih, pix);
		LOGD("texture uploaded ", iw, "x", ih, (_tex ? " DONE" : " FAIL"));
	}

	void clear_all() {
		if (_tex) { wlr_texture_destroy(_tex); _tex = nullptr; }
	}

	auto box_sizing(wf::geometry_t box, sizing mode)
	{
		int aw = box.width , iw = width ();
		int ah = box.height, ih = height();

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
