// wallpaper_config.hpp
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"

extern "C" {
	#include <drm_fourcc.h>
	#include <wlr/render/allocator.h>
	#include <wlr/render/wlr_texture.h>
	#include <wlr/render/drm_format_set.h>
}

class wf::wallpaper::texture_t
{
	std::shared_ptr<image_t> _src;
	wlr_buffer  *_buf = nullptr; // The buffer lives alongside the texture.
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
		auto bpp = _src->bPerPixel();

		LOGI("[texture/image] ", iw, "x", ih, " ptr:", (size_t)pix);
		// если размер другой — сбрасываем буфер и текстуру
		if (width() != iw || height() != ih) {
			clear_all();
		}
		if (fill_buffer(pix, iw, ih, bpp)) {
			make_texture(iw, ih);
		}
	}

	bool fill_buffer(const uint8_t *pix, uint32_t iw, uint32_t ih, uint8_t bpp)
	{
		uint64_t mods[] = { DRM_FORMAT_MOD_LINEAR, DRM_FORMAT_MOD_INVALID };
		wlr_drm_format drm;
		drm.format    = DRM_FORMAT_ABGR8888;
		drm.modifiers = mods;
		drm.capacity  = drm.len = 2;
		// the allocator creates a buffer with the format ABGR (RGBA in little-endian)
		if (!_buf && !(_buf = wlr_allocator_create_buffer(wf::get_core().allocator, iw, ih, &drm))) {
			LOGE("can't allocate wlr-buffer ABGR8888");
			return false;
		}
		uint32_t dfmt = 0, x,y;
		size_t stride = 0, row_size = (size_t)iw * bpp;
		uint8_t *data = nullptr;
		// ~~~
		if (!wlr_buffer_begin_data_ptr_access(_buf,WLR_BUFFER_DATA_PTR_ACCESS_READ | WLR_BUFFER_DATA_PTR_ACCESS_WRITE,
			(void**)&data, &dfmt, &stride)) {
			LOGE("can't open wlr-buffer for write");
			wlr_buffer_drop(_buf); _buf = nullptr;
			return false;
		}
		if (stride == row_size)
			memcpy(data, pix, row_size*ih);
		else for (y = 0; y < ih; y++) {
			auto *dst = data + stride*y;
			auto *src = pix + row_size*y;
			for (x = 0; x < iw; x++) {
				dst[x*4 + 0] = src[x*bpp + 0];
				dst[x*4 + 1] = src[x*bpp + 1];
				dst[x*4 + 2] = src[x*bpp + 2];
				dst[x*4 + 3] = bpp == 4 ? src[x*bpp + 3] : 0xFF;
			}
		}
		wlr_buffer_end_data_ptr_access(_buf);
		return true;
	}

	void make_texture(uint32_t iw, uint32_t ih) {
		bool clr = false;
		if (_tex) {
			pixman_region32_t dmg;
			pixman_region32_init_rect(&dmg, 0, 0, iw, ih);
			clr = !wlr_texture_update_from_buffer(_tex, _buf, &dmg);
			pixman_region32_fini(&dmg);
			if (clr)
				wlr_texture_destroy(_tex);
		}
		if(!_tex || clr)
			_tex = wlr_texture_from_buffer(wf::get_core().renderer, _buf);
	}

	void clear_all() {
		if (_tex) { wlr_texture_destroy(_tex); _tex = nullptr; }
		if (_buf) { wlr_buffer_drop    (_buf); _buf = nullptr; }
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
