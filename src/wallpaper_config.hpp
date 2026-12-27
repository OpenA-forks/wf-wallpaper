/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 OpenA git@github.com:OpenA
 */
#pragma once

#include "wallpaper_def.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <array>

class wf::wallpaper::config_t
{
	part_pos_t _img{0,0}, _wsi{0,0};
	duration_t _clock;

	std::string _outs;
	std::array<uint16_t, 20> wsi_list{}; // workspaces list

	static inline std::vector<std::string> img_list; // list of images paths
	static inline std::vector<part_pos_t>  list_idx;

	wf::color_t _color= {0.1, 0.1, 0.1, 1.0};
	cfg_params_t _d   = DEFAULT_CFG_PARAMS();

public:

	config_t() {};

	bool read_specificitys(const std::string &sec_name)
	{
		auto wksp = opt_value<std::string>(sec_name +"/workspaces", "");
		auto outs = opt_value<std::string>(sec_name +"/outputs"   , "");

		if (!outs.empty() && match_item::empty != match_output_name("-", outs))
			_outs = outs;
		if (!wksp.empty())
			_wsi.count = parse_number_list(wsi_list, wksp);

		return specificity() > 0;
	}
	void read_appearance(const std::string &sec_name)
	{
		std::string ph, sm, am;
		int fd, iv;

		sm = opt_value<std::string>(sec_name +"/sizing"     , "");
		am = opt_value<std::string>(sec_name +"/animation"  , "");
		ph = opt_value<std::string>(sec_name +"/path"       , "");
		fd = opt_value<int>        (sec_name +"/duration"   , 500);
		iv = opt_value<int>        (sec_name +"/interval"   , 0);

		_color      = opt_value<wf::color_t>(sec_name +"/color"         , _color);
		_d.instant  = opt_value<bool>       (sec_name +"/instant_switch", false);

		_d.interval = (iv * 1000);
		_d.duration = (_d.reverse = fd < 0) ? -fd : fd;

		_d.mode = sm == "stretch" ? sizing::stretch :
		          sm == "fit"     ? sizing::fit     : sizing::fill;
		_d.anim = am == "sigmoid" ? smooth::sigmoid :
		          am == "circle"  ? smooth::circle  : smooth::linear;

		if (!ph.empty())
			add_images_path(ph);
	}
	void add_images_path(const std::string &path)
	{
		std::filesystem::path f(path);
		auto len = (uint16_t)img_list.size();
		auto ext = f.extension();
		auto key = f.string();

		int i = part_pos_t{0,len}.index_of(img_list, key);
		if (i >= 0) {
			_img = list_idx.at(i);
		} else
		if (ext == ".txt") { // Рarse the lists once, thereafter, we only perform lookups.
			if((_img.count = read_files_list(img_list, f))) {
				_img.index = len;
				for (i = 0; i < _img.count; i++)
					list_idx.push_back({uint16_t(len+i),1});
				img_list.push_back(key);
				list_idx.push_back(_img);
			}
		} else if (
			ext == ".png" || 
#ifdef HAVE_LIBJPEG
			ext == ".jpg" || ext == ".jpeg" ||
#endif
			ext == ".bmp" || ext == ".tga"
		) {
			img_list.push_back(key);
			list_idx.push_back({len,1});
			_img.index = len;
			_img.count = 1;
		} else
			LOGE("unsupported image file: ", f);
	}
	/** Number of specified selector axes:
	* 2 — output+workspace,
 	* 1 — one axis (the other is unrestricted),
	* 0 — none (invalid section). */
	int specificity() const {
		return 2 - !_wsi.count - !_outs.size();
	}
	auto img_at(int el_ms) const {
		int n = _img.count, i = _img.index, d =_d.interval;
		if (n == 0)
			return std::string("");
		return img_list.at(
			i + (n > 1 && d > 0 && el_ms > 0 ? (el_ms / d) % n : 0));
	}
	uint32_t remain_to_next(int el_ms) const {
		int n = _img.count, d = _d.interval;
		if (n <= 1 || d <= 0)
			return 0;
		return d - (el_ms > 0 ? el_ms % d : 0);
	}
	bool match_output(const std::string &out) const {
		return !_outs.size() || match_item::found == match_output_name(_outs, out);
	}
	bool has_workspace(int idx) const {
		return !_wsi.count || -1 != _wsi.index_of(wsi_list, idx);
	}
	bool has_instant_switch() const {
		return _d.instant;
	}
	auto get_color () const { return _color; }
	auto get_params() const { return _d; }
	int  gallery_id() const { return (int)_img.index + (_img.count > 1 ? _img.count : 0); }
	int  imgs_count() const { return _img.count; }
	int  time_stamp() { return _clock.elapsed(); }
	void reset_time() { /*~~*/ _clock.restart(); }
	void skip_image() {
		if (_d.interval > 0)
			_clock.time_back(_d.interval); // elapsed increases by an interval → index +1
	}

	// "1, 5, 10" → {0, 4, 9}; empty tokens are silently skipped.
	template<typename T>
	static size_t parse_number_list(T &list, const std::string &opt)
	{
		size_t start = 0, n = 0;
		while (start <= opt.size()) {
			if (n >= list.size()) {
				LOGE("workspace list truncated at 20 entries");
				break;
			}
			size_t end = opt.find(',', start);
			auto tok = opt.substr(start, end == std::string::npos ? end : end - start);
			if (!tok.empty()) {
				auto val = wf::option_type::from_string<int>(tok);
				int num = val ? val.value() - 1 : -1;
				if (num < 0) {
					LOGE("invalid workspace number \"", tok, "\" ignored");
				} else {
					list[n++] = num;
				}
			}
			if (end == std::string::npos)
				break;
			start = end + 1;
		}
		return n;
	}

	// "DP-1, eDP-1" — with whitespace trimmed.
	static match_item match_output_name(const std::string &name, const std::string &opt)
	{
		match_item m = match_item::empty;
		size_t start = 0;
		while (start <= opt.size()) {
			size_t end = opt.find(',', start);
			auto tok = opt.substr(start,
				end == std::string::npos ? std::string::npos : end - start);
			auto begin = tok.find_first_not_of(" \t");
			if (begin != std::string::npos) {
				auto last = tok.find_last_not_of(" \t");
				if (tok.compare(begin, last - begin + 1, name) == 0)
					return match_item::found;
				m = match_item::none;
			}
			if (end == std::string::npos)
				break;
			start = end + 1;
		}
		return m;
	}

	/** `list.txt` format like as in ffmpeg:
	* - One path or filename per line. 
	* - Empty lines and leading/trailing whitespace are ignored
	* - Relative paths are interpreted relative to the directory containing the list file.
	*/
	static int read_files_list(
		std::vector<std::string> &files, const std::filesystem::path &list_path
	) {
		auto base = list_path.parent_path();

		std::ifstream inr(list_path);
		if (!inr) return 0; // The caller should catch an empty list as an error.

		int n = 0; std::string line;
		while (std::getline(inr, line))
		{
			auto b = line.find_first_not_of(" \t");
			if (b == std::string::npos)
				continue; // empty line
			auto e = line.find_last_not_of(" \t\r");
			line = line.substr(b, e - b + 1);
			std::filesystem::path p(line);
			if (p.is_relative())
				p = base / p;
			files.push_back(p.string());
			n++;
		}
		return n;
	}
	// safe options wrappe rvalue loader 
	template<typename T>
	static T opt_value(const std::string &name, T def) {
		try {
			wf::option_wrapper_t<T> w;
			w.load_option(name);
			return w.value();
		} catch (const std::exception &e) {
			LOGE("missing read option '[", name, "]' — ", e.what());
			return def;
		}
	}
};
