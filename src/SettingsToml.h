// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// SettingsToml.h - 플러그인 설정 <-> TomlLint.toml 변환
// 순수 C++17 (Windows 의존성 없음) → 단위 테스트 가능
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "toml.hpp"
#include "Formatter.h"

namespace tomllint
{
	enum class Lang { Auto, Ko, En };

	struct Config
	{
		// [check]
		bool realtime     = true;   // 입력 중 실시간 검사
		bool onSave       = true;   // 저장 시 검사
		bool onActivate   = true;   // 파일 열기/탭 전환 시 검사
		int  delayMs      = 500;    // 실시간 검사 디바운스(ms)
		bool strict10     = true;   // TOML 1.0 엄격 모드
		std::vector<std::string> patterns{ ".toml", "Cargo.lock", "Pipfile", "poetry.lock", "uv.lock" };
		// [display]
		bool hints        = true;
		bool annotation   = true;
		bool underline    = true;
		bool statusBar    = true;
		bool statusDetail = false;
		Lang lang         = Lang::Auto;
		// [format]
		bool formatOnSave     = false;
		bool alignEntries     = true;
		bool alignComments    = true;
		bool normalizeSpacing = true;
		bool trimTrailing     = true;
		bool blankLines       = true;
		bool indentTables     = false;
		int  indentWidth      = 2;
		int  alignMaxKeyWidth = 40;
		int  commentMaxColumn = 80;
	};

	namespace cfg
	{
		inline std::string quote(std::string_view s)
		{
			std::string r = "\"";
			for (const char c : s)
			{
				switch (c)
				{
				case '"':  r += "\\\""; break;
				case '\\': r += "\\\\"; break;
				case '\t': r += "\\t";  break;
				case '\n': r += "\\n";  break;
				case '\r': r += "\\r";  break;
				default:   r += c;      break;
				}
			}
			return r + "\"";
		}
		inline const char* b(bool v) { return v ? "true" : "false"; }
		inline int clamp(int64_t v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : static_cast<int>(v)); }
		inline const char* langName(Lang l) { return l == Lang::Ko ? "ko" : (l == Lang::En ? "en" : "auto"); }
	}

	// 설정 → TOML 텍스트 (자체 포맷터로 '=' / 주석 정렬)
	inline std::string configToToml(const Config& c, const std::string& eol = "\n")
	{
		using namespace cfg;
		std::string pats;
		for (size_t i = 0; i < c.patterns.size(); ++i)
			pats += (i ? ", " : "") + quote(c.patterns[i]);

		std::string t;
		t += "# TomlLint settings\n";
		t += "# Saved automatically when options are changed from the Plugins > TOML Lint menu.\n";
		t += "# Edit and save this file in Notepad++ to apply changes immediately.\n";
		t += "# (Comments added by hand are not kept when the plugin rewrites this file.)\n";
		t += "\n[check]\n";
		t += "realtime = " + std::string(b(c.realtime)) + " # check while typing\n";
		t += "delay_ms = " + std::to_string(c.delayMs) + " # real-time check delay (100-10000)\n";
		t += "on_save = " + std::string(b(c.onSave)) + " # check when a file is saved\n";
		t += "on_activate = " + std::string(b(c.onActivate)) + " # check on file open / tab switch\n";
		t += "strict_toml10 = " + std::string(b(c.strict10)) + " # reject TOML 1.1-only syntax\n";
		t += "# files to check: \".ext\" = extension, otherwise full file name\n";
		t += "file_patterns = [" + pats + "]\n";
		t += "\n[display]\n";
		t += "language = " + quote(langName(c.lang)) + " # \"auto\" | \"ko\" | \"en\"\n";
		t += "hints = " + std::string(b(c.hints)) + " # show fix hints\n";
		t += "annotation = " + std::string(b(c.annotation)) + " # inline error box below the line\n";
		t += "underline = " + std::string(b(c.underline)) + " # squiggly underline at the error\n";
		t += "status_bar = " + std::string(b(c.statusBar)) + " # result in the status bar\n";
		t += "status_bar_detail = " + std::string(b(c.statusDetail)) + " # include the full message\n";
		t += "\n[format]\n";
		t += "on_save = " + std::string(b(c.formatOnSave)) + " # format before saving\n";
		t += "align_entries = " + std::string(b(c.alignEntries)) + " # align '='\n";
		t += "align_comments = " + std::string(b(c.alignComments)) + " # align trailing comments\n";
		t += "normalize_spacing = " + std::string(b(c.normalizeSpacing)) + " # key = value, [1, 2], { a = 1 }\n";
		t += "trim_trailing_spaces = " + std::string(b(c.trimTrailing)) + "\n";
		t += "normalize_blank_lines = " + std::string(b(c.blankLines)) + " # one blank line max, one before tables\n";
		t += "indent_tables = " + std::string(b(c.indentTables)) + " # indent sub-tables like [a.b]\n";
		t += "indent_width = " + std::to_string(c.indentWidth) + "\n";
		t += "align_max_key_width = " + std::to_string(c.alignMaxKeyWidth) + " # longer keys are not aligned\n";
		t += "comment_max_column = " + std::to_string(c.commentMaxColumn) + " # longer lines are not comment-aligned\n";

		FormatOptions o;
		o.eol = eol;
		return formatToml(t, o);
	}

	// TOML 텍스트 → 설정. 없는 키/타입이 다른 키는 기본값. 문법 오류 시 false (c 는 변경 안 함)
	inline bool configFromToml(std::string_view src, Config& c, std::string& err, uint32_t* errLine = nullptr)
	{
		using namespace cfg;
		toml::parse_result r = toml::parse(src);
		if (!r)
		{
			err = std::string(r.error().description());
			if (errLine) *errLine = r.error().source().begin.line;
			return false;
		}
		const toml::table& t = r.table();
		const Config d;
		Config n;

		const auto chk = t["check"];
		n.realtime   = chk["realtime"].value_or(d.realtime);
		n.delayMs    = clamp(chk["delay_ms"].value_or(int64_t{ d.delayMs }), 100, 10000);
		n.onSave     = chk["on_save"].value_or(d.onSave);
		n.onActivate = chk["on_activate"].value_or(d.onActivate);
		n.strict10   = chk["strict_toml10"].value_or(d.strict10);
		if (const toml::array* a = chk["file_patterns"].as_array())
		{
			n.patterns.clear();
			for (const toml::node& e : *a)
				if (const auto s = e.value<std::string>(); s && !s->empty())
					n.patterns.push_back(*s);
		}

		const auto dsp = t["display"];
		const std::string lang = dsp["language"].value_or(std::string("auto"));
		n.lang         = lang == "ko" ? Lang::Ko : (lang == "en" ? Lang::En : Lang::Auto);
		n.hints        = dsp["hints"].value_or(d.hints);
		n.annotation   = dsp["annotation"].value_or(d.annotation);
		n.underline    = dsp["underline"].value_or(d.underline);
		n.statusBar    = dsp["status_bar"].value_or(d.statusBar);
		n.statusDetail = dsp["status_bar_detail"].value_or(d.statusDetail);

		const auto f = t["format"];
		n.formatOnSave     = f["on_save"].value_or(d.formatOnSave);
		n.alignEntries     = f["align_entries"].value_or(d.alignEntries);
		n.alignComments    = f["align_comments"].value_or(d.alignComments);
		n.normalizeSpacing = f["normalize_spacing"].value_or(d.normalizeSpacing);
		n.trimTrailing     = f["trim_trailing_spaces"].value_or(d.trimTrailing);
		n.blankLines       = f["normalize_blank_lines"].value_or(d.blankLines);
		n.indentTables     = f["indent_tables"].value_or(d.indentTables);
		n.indentWidth      = clamp(f["indent_width"].value_or(int64_t{ d.indentWidth }), 1, 8);
		n.alignMaxKeyWidth = clamp(f["align_max_key_width"].value_or(int64_t{ d.alignMaxKeyWidth }), 1, 200);
		n.commentMaxColumn = clamp(f["comment_max_column"].value_or(int64_t{ d.commentMaxColumn }), 20, 1000);

		c = n;
		return true;
	}
}
