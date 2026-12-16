// wallpaper_config.hpp
#pragma once

#include "wallpaper_def.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>


class wf::wallpaper::config_t
{
	std::string _name;
	std::chrono::steady_clock::time_point _t0;

	std::vector<int>         wsi_list; // workspaces list, empty = wildcard
	std::vector<std::string> out_list; // wl outputs list, empty = wildcard
	std::vector<std::string> img_list; // list of images paths

	wf::color_t _color= {0.1, 0.1, 0.1, 1.0};
	signed int  _fade = 0, _ival = 0;
	enum sizing _mode = fill;

public:

	config_t(std::string name) : _name(std::move(name))
	{}

	void read_specificitys() {

		wf::option_wrapper_t<std::string> outs, wkspc;

		wkspc.load_option(_name +"/workspaces");
		outs .load_option(_name +"/outputs");

		parse_number_list(wsi_list, wkspc);
		parse_string_list(out_list, outs);
	}
	void read_appearance() {

		wf::option_wrapper_t<std::string> ph, sm;
		wf::option_wrapper_t<wf::color_t> bg;
		wf::option_wrapper_t<int> iv, fd;

		sm.load_option(_name +"/sizing_mode");
		fd.load_option(_name +"/duration");
		iv.load_option(_name +"/interval");
		ph.load_option(_name +"/path");
		bg.load_option(_name +"/color");

		_ival = iv.value(); _color = bg.value();
		_fade = fd.value();
		_mode = sm.value() == "stretch" ? sizing::stretch :
		        sm.value() == "fit"     ? sizing::fit : sizing::fill;

		std::filesystem::path f(ph);
		auto ext = f.extension();

		if (ext == ".txt") { // Рarse the lists once, thereafter, we only perform lookups.
			parse_files_list(img_list, f);
		} else if (
			ext == ".png" || 
			ext == ".jpg" || ext == ".jpeg" ||
			ext == ".bmp"
		) {
			img_list.push_back(f);
		} else if (f != "")
			LOGE("[", _name, "] unsupported file: ", f);
	}
	/** 2 — a specific workspace on a specific output,
	 *  1 — a wildcard along one axis,
	 *  0 — a wildcard everywhere. */
	int specificity() const {
		return 2 - (int)wsi_list.empty() - (int)out_list.empty();
	}
	auto img_at(std::chrono::steady_clock::time_point _t = std::chrono::steady_clock::now()) const
	{
		int n = img_list.size();
		if (n == 0)
			return std::string("");
		if (n == 1 || _ival <= 0)
			return img_list[0];
		auto el = std::chrono::duration_cast<std::chrono::seconds>(_t - _t0).count();
		return img_list[el > 0 ? (int)(el / _ival) % n : 0];
	}
	int time_to_next() const {
		int n = img_list.size();
		if (n <= 1 || _ival <= 0)
			return 0;
		auto now = std::chrono::steady_clock::now();
		auto rem  = std::chrono::duration_cast<std::chrono::seconds>(now - _t0).count();
		return _ival - (rem > 0 ? (int)(rem % _ival) : 0);
	}
	bool matches_workspace(int idx) const {
		for (auto i : wsi_list) {
			if (i == idx)
				return true;
		}
		return wsi_list.empty();
	}
	bool matches_output(const std::string &out) const {
		return out_list.empty() || out_list.end() != std::find(
			out_list.begin(), out_list.end(), out);
	}
	auto get_color () const { return _color; }
	auto get_name  () const { return _name; }
	auto get_sizing() const { return _mode; }
	int  get_fade  () const { return _fade; }
	int  imgs_count() const { return img_list.size(); }
	void set_time  (std::chrono::steady_clock::time_point _t) { _t0 = _t; }

	void skip_image() {
		if (_ival > 0 && !img_list.empty())
			_t0 -= std::chrono::seconds(_ival); // elapsed increases by an interval → index +1
	}

	// "1, 5, 10" → {0, 4, 9}; empty tokens are silently skipped.
	static void parse_number_list(std::vector<int> &list, const std::string &opt)
	{
		size_t start = 0;
		while (start <= opt.size()) {
			size_t end = opt.find(',', start);
			auto tok = opt.substr(start, end == std::string::npos ? end : end - start);
			if (!tok.empty()) {
				auto val = wf::option_type::from_string<int>(tok);
				int num = val ? val.value() - 1 : -1;
				if (num < 0) {
					LOGE("[wallpaper/config] invalid workspace number \"", tok, "\" ignored");
				} else {
					list.push_back(num);
				}
			}
			if (end == std::string::npos)
				break;
			start = end + 1;
		}
	}

	// "DP-1, eDP-1" → {"DP-1", "eDP-1"} — with whitespace trimmed.
	static void parse_string_list(std::vector<std::string> &list, const std::string &opt)
	{
		size_t start = 0;
		while (start <= opt.size()) {
			size_t end = opt.find(',', start);
			auto tok = opt.substr(start,
				end == std::string::npos ? std::string::npos : end - start);
			auto begin = tok.find_first_not_of(" \t");
			if (begin != std::string::npos) {
				auto last = tok.find_last_not_of(" \t");
				list.push_back(tok.substr(begin, last - begin + 1));
			}
			if (end == std::string::npos)
				break;
			start = end + 1;
		}
	}

	/** `list.txt` format like as in ffmpeg:
	* - One path or filename per line. 
	* - Empty lines and leading/trailing whitespace are ignored
	* - Relative paths are interpreted relative to the directory containing the list file.
	*/
	static void parse_files_list(
		std::vector<std::string> &files, const std::filesystem::path &list_path
	) {
		auto base = list_path.parent_path();

		std::ifstream inr(list_path);
		if (!inr) return; // The caller should catch an empty list as an error.

		std::string line;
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
		}
	}
};
