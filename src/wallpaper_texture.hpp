// wallpaper_config.hpp
#pragma once

#include "wallpaper_def.hpp"
#include "wallpaper_image.hpp"

class wf::wallpaper::texture_t
{
	std::shared_ptr<image_t> _src;
	simple_texture_t _tex {}; // tex == 0, texture not loaded
	GLenum _tex_fmt;
public:
	texture_t() {
		_tex.tex   = _tex_fmt = 0;
		_tex.width = _tex.height = 0;
	};
	texture_t(texture_t&&) = default;
	texture_t& operator=(texture_t&&) = default;
	texture_t(const texture_t&) = delete; // GL-name cannot be copied

	~texture_t() {
		if (_tex.tex) {
			OpenGL::render_begin();
			GL_CALL(glDeleteTextures(1, &_tex.tex));
			OpenGL::render_end();
		}
	}
	auto source() const { return _src; }
	auto width () const { return _tex.width; }
	auto height() const { return _tex.height; }
	bool invisible() const { return _tex.tex == 0 || _tex.width <= 0 || _tex.height <= 0; }

	// Loads/reloads content from the source
	void upload(std::shared_ptr<image_t> img) {
		/*move*/ _src = std::move(img);
		int iw = _src->width();
		int ih = _src->height();

		GLenum fmt = (_src->bPerPixel() == 4) ? GL_RGBA : GL_RGB;
		OpenGL::render_begin();
		GL_CALL(glPixelStorei(GL_UNPACK_ALIGNMENT, 1)); // RGB lines (w*3) are not multiples of 4
		if (_tex.tex && _tex.width == iw && _tex.height == ih && fmt == _tex_fmt) {
			// Same size — we simply overwrite the pixels; the GL name remains.
			GL_CALL(glBindTexture(GL_TEXTURE_2D, _tex.tex));
			GL_CALL(glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
				_tex.width, _tex.height,
				fmt, GL_UNSIGNED_BYTE, _src->pixels()));
		} else {
			if (_tex.tex) // the size has changed — the old name will no longer be of any use
				GL_CALL(glDeleteTextures(1, &_tex.tex));
			GL_CALL(glGenTextures(1, &_tex.tex));
			GL_CALL(glBindTexture(GL_TEXTURE_2D, _tex.tex));
			GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR));
			GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
			GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
			GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
			GL_CALL(glTexImage2D(GL_TEXTURE_2D, 0, fmt,
				(_tex.width = iw), (_tex.height = ih), 0,
				(_tex_fmt = fmt), GL_UNSIGNED_BYTE, _src->pixels()));
		}
		GL_CALL(glBindTexture(GL_TEXTURE_2D, 0));
		OpenGL::render_end();
	}

	void draw(const wf::render_target_t& fb, sizing mode, double alpha)
	{
		if (alpha <= 0.0 || invisible())
			return; // not loaded, download failed, or invisible — do not draw anything
		auto bx = fb.geometry;

		if (mode != sizing::stretch && (_tex.width != bx.width || _tex.height != bx.height))
			bx = box_sizing(bx, _tex.width, _tex.height, mode == sizing::fill);

		OpenGL::render_texture(_tex.tex, fb, bx,
			glm::vec4(1.0, 1.0, 1.0, alpha),
			OpenGL::TEXTURE_TRANSFORM_INVERT_Y);
	}

	static wf::geometry_t box_sizing(wf::geometry_t box, double iw, double ih, bool fullfill = false)
	{
		int aw = box.width ; double sw = aw / iw;
		int ah = box.height; double sh = ah / ih;

		double sc = fullfill ? std::max(sw, sh) : std::min(sw, sh);

		box.x += (aw - (box.width  = (int)std::round(iw * sc))) / 2;
		box.y += (ah - (box.height = (int)std::round(ih * sc))) / 2;

		return box;
	}
};
