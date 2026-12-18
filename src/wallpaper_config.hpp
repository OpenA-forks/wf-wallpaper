// wallpaper_config.hpp
#pragma once

#include "wallpaper_def.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>


class wf::wallpaper::config_t
{
	std::string _name;
	duration_t _clock;

	std::vector<int>         wsi_list; // workspaces list, empty = wildcard
	std::vector<std::string> out_list; // wl outputs list, empty = wildcard
	std::vector<std::string> img_list; // list of images paths

	wf::color_t _color= {0.1, 0.1, 0.1, 1.0};
	cfg_params_t _d   = DEFAULT_CFG_PARAMS();

public:

	config_t(std::string name) : _name(std::move(name))
	{}

	void read_specificitys() {

		std::string outs, wkspc;

		wkspc = opt_value<std::string>(_name +"/workspaces", "");
		outs  = opt_value<std::string>(_name +"/outputs", "");

		parse_number_list(wsi_list, wkspc);
		parse_string_list(out_list, outs);
	}
	void read_appearance() {

		std::string ph, sm, am;
		int fd, iv;

		sm = opt_value<std::string>(_name +"/sizing_mode", "");
		am = opt_value<std::string>(_name +"/animation"  , "");
		ph = opt_value<std::string>(_name +"/path"       , "");
		fd = opt_value<int>        (_name +"/duration"   , 500);
		iv = opt_value<int>        (_name +"/interval"   , 0);

		_color      = opt_value<wf::color_t>(_name +"/color"         , _color);
		_d.instant  = opt_value<bool>       (_name +"/instant_switch", false);

		_d.interval = (iv * 1000);
		_d.duration = (_d.reverse = fd < 0) ? -fd : fd;

		_d.mode = sm == "stretch" ? sizing::stretch :
		          sm == "fit"     ? sizing::fit     : sizing::fill;
		_d.anim = am == "sigmoid" ? smooth::sigmoid :
		          am == "circle"  ? smooth::circle  : smooth::linear;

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
	auto img_at(int el_ms) const {
		int n = img_list.size();
		if (n == 0)
			return std::string("");
		return img_list[
			n > 1 && _d.interval > 0 && el_ms > 0 ? (el_ms / _d.interval) % n : 0];
	}
	uint32_t remain_to_next(int el_ms) const {
		int n = img_list.size();
		if (n <= 1 || _d.interval <= 0)
			return 0;
		return _d.interval - (el_ms > 0 ? el_ms % _d.interval : 0);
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
	auto get_params() const { return _d; }
	int  imgs_count() const { return img_list.size(); }
	bool is_instant() const { return _d.instant; }
	int  time_stamp() { return _clock.elapsed(); }
	void reset_time() { _clock.time_start(0); }
	void skip_image() {
		if (_d.interval > 0)
			_clock.time_back(_d.interval); // elapsed increases by an interval → index +1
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
