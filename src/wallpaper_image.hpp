// wallpaper_image.hpp
#pragma once

#include "wallpaper_def.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>

# include "lodepng/lodepng.h"

#ifdef HAVE_LIBJPEG
# include <jpeglib.h>
#endif

class wf::wallpaper::image_t
{
	static inline std::unordered_map<std::string, std::weak_ptr<image_t>> _cache;

	std::vector<uint8_t> _pixels;
	struct { uint32_t _iw:24, _r:8, _ih:24, _bpp:8; };
public:
	image_t(std::vector<uint8_t> pix, uint32_t w, uint32_t h, uint8_t bpp) :
		_pixels(std::move(pix)), _iw(w), _ih(h), _bpp(bpp)
	{}
	int width    () const { return _iw; }
	int height   () const { return _ih; }
	int bPerPixel() const { return _bpp; }
	int rowStride() const { return _iw * _bpp; }

	const uint8_t *pixels() const { return _pixels.data(); }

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

			if (buf[0] == 'B' &&
				buf[1] == 'M' &&
				buf[2] == 'P')
			 return png_decode(buf, true);
		}
		return nullptr;
	}

	static auto png_decode(const std::vector<uint8_t> &src, bool raw_bmp = false) -> std::shared_ptr<image_t>
	{
		std::vector<uint8_t> pix;
		uint32_t w = 0, h = 0, bpp = 4;

		if (raw_bmp) {
			// where the pixel data starts
			uint32_t offset = src[10] | ((uint32_t)src[11] << 8);
			// read width and height from BMP header
			w = (src[18] | ((uint32_t)src[19] << 8)) | ((uint32_t)src[20] << 16) | ((uint32_t)src[21] << 24);
			h = (src[22] | ((uint32_t)src[23] << 8)) | ((uint32_t)src[24] << 16) | ((uint32_t)src[25] << 24);
			// height is signed: a negative value indicates a top-down BMP
			// the rows in the file are already in the correct order, 
			bool top_down = h & 0x80000000;
			if ( top_down ) h = 0 - h;
			// read bit per pixel and perform to bytes per pixel
			bpp = src[28] / 8;
			if (bpp < 3 || bpp > 4) {
				LOGE("[wallpaper/image] only 24/32-bit color BMPs are supported.");
				return nullptr;
			}
			// The amount of scanline bytes is width of image times channels
			uint32_t row_stride = ((w * bpp + 3) / 4) * 4;
			uint32_t bytes_size = w * bpp * h;
			if (src.size() < (bytes_size + offset)) {
				LOGE("[wallpaper/image] BMP header data is corrupt");
				return nullptr;
			}
			pix.resize(bytes_size);
			// There are 3 differences between BMP and the raw image buffer:
			// - it's upside down
			// - it's in BGR instead of RGB format (or BRGA instead of RGBA)
			for(uint32_t dst = 0; bytes_size > dst; dst += bpp) {
				uint32_t col = dst % row_stride;
				uint32_t row = dst / row_stride;
				uint32_t pos = col + row_stride * (top_down ? row : (h - 1 - row)) + offset;
				pix[dst+0] = src[pos+2]; // R
				pix[dst+1] = src[pos+1]; // G
				pix[dst+2] = src[pos+0]; // B
				if (bpp == 4)
					pix[dst+3] = src[pos+3]; // A
			}
		} else if (auto e = lodepng::decode(pix, w, h, src)) {
			LOGE("[wallpaper/image] ", lodepng_error_text(e));
			return nullptr;
		}
		return std::shared_ptr<image_t>(new image_t(std::move(pix), w, h, bpp));
	}

	static auto jpg_decode(const std::vector<uint8_t> &src) -> std::shared_ptr<image_t>
	{
		jpeg_error_mgr djerr;
		jpeg_decompress_struct jdec;

		djerr.trace_level = 0;
		djerr.error_exit = [](j_common_ptr cinfo) {
			char error_msg[JMSG_LENGTH_MAX];
			// Call the function pointer to get the error message
			(*cinfo->err->format_message)(cinfo, error_msg);
			LOGE("[wallpaper/image] ", error_msg);
		};
		jdec.err = jpeg_std_error(&djerr);
		// Initialize the JPEG decompression object with default error handling.
		jpeg_create_decompress(&jdec);
		// hook src data for decompressor
		jpeg_mem_src(&jdec, src.data(), src.size());
		// this sets default decompress params,
		// then read from img header e.g. colorspace, w/h etc
		jpeg_read_header(&jdec, TRUE);
		jdec.out_color_space = JCS_RGB;
		jpeg_start_decompress(&jdec);

		uint32_t w = jdec.output_width;
		uint32_t h = jdec.output_height;
		uint32_t bpp = jdec.output_components; // 3 for JCS_RGB

		std::vector<uint8_t> pix(size_t(w) * h * bpp);
		// pointers to rows; the decoder writes one row per call
		std::vector<JSAMPROW> rows(h);
		for (uint32_t y = 0; y < h; y++)
			rows[y] = pix.data() + size_t(y) * w * bpp;

		while (jdec.output_scanline < jdec.output_height)
			jpeg_read_scanlines(&jdec, rows.data() + jdec.output_scanline,
						h - jdec.output_scanline);

		jpeg_finish_decompress(&jdec);
		jpeg_destroy_decompress(&jdec);

		return std::shared_ptr<image_t>(new image_t(std::move(pix), w, h, bpp));
	}
};
