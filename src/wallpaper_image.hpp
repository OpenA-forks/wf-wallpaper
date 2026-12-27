/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 OpenA git@github.com:OpenA
 */
#pragma once

#include "wallpaper_def.hpp"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>

# include "lodepng.h"
extern "C" {
#include <drm_fourcc.h>
#include <wlr/render/allocator.h>
#include <wlr/render/drm_format_set.h>

#ifdef IMAGE_USE_WLR_BUFFER
# define ERR_DATA_T "wlr-buffer"
# define DEL_BUF_DATA(_B) \
	wlr_buffer_drop(_B)
# define BEGIN_RW_BUF(_I,_P,_F,_S) \
	(_I->_opened = wlr_buffer_begin_data_ptr_access(_I->_buf, WLR_BUFFER_DATA_PTR_ACCESS_READ | WLR_BUFFER_DATA_PTR_ACCESS_WRITE, (void**)&_P, &_F, &_S))
# define END_RW_BUF(_I,_P) \
	wlr_buffer_end_data_ptr_access(_I->_buf), _I->_opened = false, _P = nullptr
#else
# define ERR_DATA_T "pixel-data"
# define DEL_BUF_DATA(_B) delete [](_B)
# define BEGIN_RW_BUF(_I,_P,_F,_S) (_I->_opened = (bool)(_P = _I->_buf) && _S && (_F = _I->format()))
# define END_RW_BUF(_I,_P) _I->_opened = false, _P = nullptr
#endif
#define IS_BUF_OPENED(_I) (_I && _I->_buf && _I->_opened)
}

#ifdef HAVE_LIBJPEG
# include <jpeglib.h>
#endif

class wf::wallpaper::image_t
{
	static inline std::unordered_map<std::string, std::weak_ptr<image_t>> _cache;

#ifdef IMAGE_USE_WLR_BUFFER
	wlr_buffer *_buf;
#else
	uint8_t *_buf;
#endif
	uint32_t _iw:24, _r1:8, _ih:24, _r2:6, _opened:1, _is_bgra8:1;

public:
	image_t(uint32_t w, uint32_t h, bool use_bgra8 = false) {
		_iw = w, _r1 = 0, _opened   = false;
		_ih = h, _r2 = 0, _is_bgra8 = use_bgra8;
#ifdef IMAGE_USE_WLR_BUFFER
		wlr_drm_format drm = {
			(use_bgra8 ? DRM_FORMAT_ARGB8888 : DRM_FORMAT_ABGR8888),
			2,2,
			(uint64_t[]){DRM_FORMAT_MOD_LINEAR,DRM_FORMAT_MOD_INVALID}
		};
		_buf = wlr_allocator_create_buffer(wf::get_core().allocator, w, h, &drm);
#else
		_buf = new uint8_t[w * h * 4];
#endif
	}
	~image_t() {
		if (_buf) DEL_BUF_DATA(_buf);
	}
	auto width () const { return _iw; }
	auto height() const { return _ih; }
	auto format() const { return _is_bgra8 ? DRM_FORMAT_ARGB8888 : DRM_FORMAT_ABGR8888; }
	auto buffer() const { return _buf; }

	static inline void row_cpy(uint8_t *dst, const uint8_t *src, size_t n, uint32_t bpp, bool has_alpha = false)
	{
		for (size_t o = 0, i = 0; o < n; o += 4, i += bpp) {
			dst[o+0] = src[i+0]; // B
			dst[o+1] = src[i+1]; // G
			dst[o+2] = src[i+2]; // R
			dst[o+3] = has_alpha ? src[i+3] : 0xFF;
		}
	}

	static auto load(const std::string &path) -> std::shared_ptr<image_t>
	{
		std::error_code ec;
		auto res_path = std::filesystem::canonical(path, ec);
		if (ec) {
			LOGE("[wallpaper/image] cannot resolve path ", path, ": ", ec.message());
			return nullptr;
		}
		auto it = _cache.begin();
		auto sp = _cache.end();
		// Look for images already loaded in the cache
		while (it != _cache.end()) {
			// simultaneously cleaning up entries for which no one holds a shared_ptr anymore.
			if (it->second.expired()) {
				it = _cache.erase(it);
			} else {
				if (it->first == res_path)
					sp = it;
				it++;
			}
		}
		if (sp != _cache.end()) {
			return sp->second.lock();
		}
		if (auto img = read_file(res_path)) {
			_cache.emplace(res_path, img);
			return img;
		}
		LOGE("[wallpaper/image] cannot load ", res_path.string());
		return nullptr;
	}

	static auto read_file(const std::filesystem::path &path) -> std::shared_ptr<image_t>
	{
		std::ifstream fs(path, std::ios::binary | std::ios::ate);
		if (!fs) {
			LOGE("[wallpaper/image] error opening ", path.filename());
			return nullptr;
		}
		auto end = fs.tellg();
		if (end < 0) {
			LOGE("[wallpaper/image] error reading ", path.filename());
			return nullptr;
		}
		size_t size = static_cast<size_t>(end);
		if (size < 64) {
			LOGE("[wallpaper/image] file is too small ", path.filename(), " = ", std::to_string(size), "B");
			return nullptr;
		}
		fs.seekg(0);

		std::vector<uint8_t> buf(size);
		if (fs.read(reinterpret_cast<char *>(buf.data()), size)) {

			if (buf[0] == 0xFF &&
				buf[1] == 0xD8 &&
				buf[2] == 0xFF)
			 return jpg_decode(buf);

			if (buf[0] == 0x89 &&
				buf[1] == 'P' &&
				buf[2] == 'N' &&
				buf[3] == 'G')
			 return png_decode(buf);

			bool is_bmp = (buf[0] == 'B' && buf[1] == 'M');
			if ( is_bmp || (// TGA
				(buf[1] == 0 || buf[1] == 1) && // cmap=[0-1], type=[0-11],32,33
				(buf[2] == 32|| buf[2] == 33 || buf[2] <= 11)))
			 return raw_decode(buf, is_bmp);
		}
		return nullptr;
	}

	static auto png_decode(const std::vector<uint8_t> &src) -> std::shared_ptr<image_t>
	{
		LodePNGState st;
		uint32_t w = 0, h = 0, f = 0, err = 200;
		lodepng_state_init(&st);
		if (auto e = lodepng_inspect(&w, &h, &st, src.data(), src.size())) {
			LOGE("read PNG header: ", lodepng_error_text(e));
			return nullptr;
		}
		std::shared_ptr<image_t> img(new image_t(w, h));
		if (!img->buffer()) {
			LOGE("can't allocate " ERR_DATA_T ": ",w,"x",h," [RGBA8]");
			return nullptr;
		}
		uint8_t *pix; size_t stride = w * 4;
		if (BEGIN_RW_BUF(img, pix, f, stride)) {
			// lodepng output is R,G,B,A per pixel — that is exactly DRM_FORMAT_ABGR8888
			err = lodepng_decode_rgba8_direct(&st, pix, stride, w, h, src.data(), src.size());
			END_RW_BUF(img, pix);
		}
		lodepng_state_cleanup(&st);
		if (err) {
			switch (err) {
			case 200: LOGE("can't open " ERR_DATA_T " for write"); break;
			case 201: LOGE("buffer stride is less than PNG row size: ", stride, "<", size_t(w)*4); break;
			case 202: LOGE("PNG chunk wrong size"); break;
			case 203: LOGE("PNG bad IDAT size"); break;
			default:  LOGE("PNG decode error: ", lodepng_error_text(err));
			}
			return nullptr;
		}
		return img;
	}

	static auto raw_decode(const std::vector<uint8_t> &src, bool raw_bmp = false) -> std::shared_ptr<image_t>
	{
		uint32_t f = 0; uint8_t *pix;
		uint32_t w = 0, h = 0, off = 0, bpp = 0;
		size_t row_bytes, src_stride, stride;
		bool top_down = false, rle = false;

		if (raw_bmp) {
			// where the pixel data starts
			off = (src[10] | ((uint32_t)src[11] << 8)) | ((uint32_t)src[12] << 16) | ((uint32_t)src[13] << 24);
			// read width and height from BMP header
			w = (src[18] | ((uint32_t)src[19] << 8)) | ((uint32_t)src[20] << 16) | ((uint32_t)src[21] << 24);
			h = (src[22] | ((uint32_t)src[23] << 8)) | ((uint32_t)src[24] << 16) | ((uint32_t)src[25] << 24);
			// height is signed: a negative value indicates a top-down BMP
			// the rows in the file are already in the correct order, 
			/**/ top_down = h & 0x80000000;
			if ( top_down ) h = 0 - h;
			// read bit per pixel
			bpp = src[28];
		} else {
			// pixel data starts after the 18-byte header and the optional image ID
			off = src[0] + 18;
			// [2] image type
			if (src[2] == 10) rle = true; else   // RLE true-color
			if (src[2] == 2) rle = false; else { // Uncompressed true-color
				LOGE("only uncompressed/RLE true-color TGAs are supported.");
				return nullptr;
			};
			// [8..9] width, [10..11] height (LE)
			w = src[8]  | ((uint16_t)src[9]  << 8);
			h = src[10] | ((uint16_t)src[11] << 8);
			// [16] bits per pixel
			bpp = src[16];
			// [17] descriptor: (bit 5) origin at the upper-left corner — rows are top-down
			top_down = src[17] & 0x20;
		}
		// check bit per pixel and perform to bytes per pixel
		if (bpp == 32) bpp = 4; else
		if (bpp == 24) bpp = 3; else {
			LOGE("only 24/32-bit color BMP/TGA are supported.");
			return nullptr;
		};
		// The amount of scanline bytes is width of image times channels
		row_bytes = stride = w * 4;
		src_stride = w * bpp; // TGA rows have no padding
		if (raw_bmp) // BMP step through the source (with padding)
			src_stride = ((src_stride + 3) / 4) * 4;
		if (!rle && src.size() < (src_stride * h + off)) {
			LOGE("BMP/TGA header data is corrupt");
			return nullptr;
		}
		std::shared_ptr<image_t> img(new image_t(w, h, true));
		if (!img->buffer()) {
			LOGE("can't allocate " ERR_DATA_T ": ",w,"x",h," [BGRA8]");
			return nullptr;
		}
		if(!BEGIN_RW_BUF(img, pix, f, stride)) {
			LOGE("can't open " ERR_DATA_T " for write");
			return nullptr;
		}
		if (rle) {
			const uint32_t need_px = w * h; // destination counted in pixels, not bytes
			for(size_t ip = off, op = 0; op < need_px && ip < src.size();) {
				uint8_t hdr = src[ip++];
				size_t count = (hdr & 0x7F) + 1;
				uint32_t col = op % w, row = op / w;
				uint32_t drow = top_down ? row : h - 1 - row;

				if (hdr & 0x80) {
					// RLE packet: one pixel repeated count times
					if ((ip + bpp) > src.size() || (op + count) > need_px)
						break;
					row_cpy(pix + (stride * drow + col * 4), // bpp = 0: the source pixel stays in place across the run
					        src.data() + ip, count * 4, 0, bpp == 4);
					op += count;
					ip += bpp;
				} else {
					// raw packet: count pixels as is
					if ((ip + count * bpp) > src.size() || (op + count) > need_px)
						break;
					row_cpy(pix + (stride * drow + col * 4),
					        src.data() + ip, count * 4, bpp, bpp == 4);
					op += count;
					ip += count * bpp;
				}
			}
		} else {
			for(uint32_t y = 0; y < h; y++) {
				size_t row = src_stride * (top_down ? y : h - 1 - y) + off;
				if (bpp == 4) // 32-bit rows are already B,G,R,A: line-by-line copy with vertical flip
					memcpy(pix + stride * y, src.data() + row, row_bytes);
				else // 24-bit uncompressed: pixel loop, padding strips fall out of stride
					row_cpy(pix + stride * y, src.data() + row, row_bytes, 3, false);
			}
		}
		END_RW_BUF(img, pix);
		return img;
	}

	static auto jpg_decode(const std::vector<uint8_t> &src) -> std::shared_ptr<image_t>
	{
#ifdef HAVE_LIBJPEG
		jpeg_error_mgr djerr;
		jpeg_decompress_struct jdec;

		djerr.trace_level = 0;
		djerr.error_exit = [](j_common_ptr cinfo) {
			char error_msg[JMSG_LENGTH_MAX];
			// Call the function pointer to get the error message
			(*cinfo->err->format_message)(cinfo, error_msg);
			LOGE(error_msg);
			throw cinfo->err->msg_code;
		};
		jdec.err = jpeg_std_error(&djerr);

		std::shared_ptr<image_t> img;
		uint8_t *pix = nullptr;
		try {
			// Initialize the JPEG decompression object with default error handling.
			jpeg_create_decompress(&jdec);
			// hook src data for decompressor
			jpeg_mem_src(&jdec, src.data(), src.size());
			// this sets default decompress params,
			// then read from img header e.g. colorspace, w/h etc
			jpeg_read_header(&jdec, TRUE);
			jdec.out_color_space = JCS_EXT_RGBA;
			jpeg_start_decompress(&jdec);

			uint32_t w = jdec.output_width, f = 0;
			uint32_t h = jdec.output_height;
			size_t rws = size_t(w) * 4;

			img.reset(new image_t(w, h));

			if (!img->buffer()) {
				LOGE("can't allocate " ERR_DATA_T ": ",w,"x",h," [RGBA8]");
				throw -1;
			}
			if(!BEGIN_RW_BUF(img, pix, f, rws)) {
				LOGE("can't open " ERR_DATA_T " for write");
				throw -2;
			}
			// pointers to rows; the decoder writes one row per call
			std::vector<JSAMPROW> rows(h);
			for (uint32_t y = 0; y < h; y++)
				rows[y] = pix + rws * y;

			JDIMENSION dim;
			while ((dim = jdec.output_scanline) < jdec.output_height)
				jpeg_read_scanlines(&jdec, rows.data() + dim, h - dim);

			END_RW_BUF(img, pix);
			jpeg_finish_decompress(&jdec);
			jpeg_destroy_decompress(&jdec);

			return img;
		} catch(int ecode) {
			jpeg_destroy_decompress(&jdec);
			if (IS_BUF_OPENED(img))
				END_RW_BUF(img, pix);
			return nullptr;
		}
#else
		LOGW("the plugin was built without libjpeg support");
		return nullptr;
#endif
	}
};
