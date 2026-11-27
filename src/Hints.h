// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// Hints.h - toml++ 오류 메시지 + 오류 줄 내용으로 "흔한 실수" 힌트 판별
// 순수 C++17 (Windows 의존성 없음) → 단위 테스트 가능
#pragma once
#include <cctype>
#include <initializer_list>
#include <string>
#include <string_view>

namespace tomllint
{
	enum class Hint
	{
		None,
		BoolCase,       // True / FALSE
		NoNull,         // null / None / nil
		YesNo,          // yes / no / on / off
		Unquoted,       // a = hello
		UnclosedString, // a = "abc
		Duplicate,      // 키/테이블 중복
		Colon,          // a: 1
		KeySpace,       // a b = 1
		OnePerLine,     // a = 1 b = 2
		MissingValue,   // a =
		LeadingZero,    // a = 01
		Escape,         // "C:\path"
		ArrayClose,     // [1, 2
		InlineClose,    // {x = 1
		HeaderClose,    // [table
		InvalidDate,    // 2024-02-30
		Count
	};

	namespace detail
	{
		inline bool has(std::string_view s, std::string_view sub) { return s.find(sub) != std::string_view::npos; }

		inline std::string lower(std::string_view s)
		{
			std::string r(s);
			for (auto& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return r;
		}

		inline bool isWordChar(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }

		// col(0-based, code point) → byte offset
		inline size_t byteOffset(std::string_view line, size_t colCp)
		{
			size_t b = 0, cp = 0;
			while (b < line.size() && cp < colCp)
			{
				++b;
				while (b < line.size() && (static_cast<unsigned char>(line[b]) & 0xC0) == 0x80) ++b;
				++cp;
			}
			return b;
		}

		inline std::string_view wordAt(std::string_view line, size_t b)
		{
			if (b >= line.size() || !isWordChar(line[b])) return {};
			size_t s = b, e = b;
			while (s > 0 && isWordChar(line[s - 1])) --s;
			while (e < line.size() && isWordChar(line[e])) ++e;
			return line.substr(s, e - s);
		}

		// '=' 뒤 첫 토큰 (문자로 시작할 때만)
		inline std::string_view valueWord(std::string_view line)
		{
			const size_t eq = line.find('=');
			if (eq == std::string_view::npos) return {};
			size_t s = eq + 1;
			while (s < line.size() && (line[s] == ' ' || line[s] == '\t')) ++s;
			size_t e = s;
			while (e < line.size() && isWordChar(line[e])) ++e;
			return line.substr(s, e - s);
		}

		inline bool in(const std::string& w, std::initializer_list<const char*> list)
		{
			for (auto* x : list) if (w == x) return true;
			return false;
		}
	}

	// msg: toml++ description (UTF-8), line: 오류 줄 텍스트 (UTF-8), colCp: 0-based code point
	inline Hint findHint(std::string_view msg, std::string_view line, size_t colCp)
	{
		using namespace detail;

		std::string_view word = wordAt(line, byteOffset(line, colCp));
		if (word.empty()) word = valueWord(line);
		const std::string lw = lower(word);

		const bool valueErr = has(msg, "could not determine value type") || has(msg, "parsing boolean")
			|| has(msg, "expected 'nan'") || has(msg, "expected 'inf'")
			|| has(msg, "expected 'true'") || has(msg, "expected 'false'");

		if (valueErr)
		{
			if (in(lw, { "true", "false" }) && lw != std::string(word)) return Hint::BoolCase;
			if (in(lw, { "null", "none", "nil", "undefined" }))         return Hint::NoNull;
			if (in(lw, { "yes", "no", "on", "off" }))                   return Hint::YesNo;
			if (!word.empty() && std::isalpha(static_cast<unsigned char>(word[0]))) return Hint::Unquoted;
		}

		if (has(msg, "unknown escape sequence") || has(msg, "unicode scalar sequence")) return Hint::Escape;
		if ((has(msg, "control characters") && (has(msg, "saw '\\n'") || has(msg, "saw '\\r'")))
			|| (has(msg, "string: encountered end-of-file")))       return Hint::UnclosedString;
		if (has(msg, "cannot redefine"))                            return Hint::Duplicate;
		if (has(msg, "expected '=', saw ':'"))                      return Hint::Colon;
		if (has(msg, "expected '='"))                               return Hint::KeySpace;
		if (has(msg, "expected a comment or line break"))           return Hint::OnePerLine;
		if (has(msg, "expected value, saw"))                        return Hint::MissingValue;
		if (has(msg, "leading zeroes"))                             return Hint::LeadingZero;
		if (has(msg, "array: expected comma or closing ']'")
			|| has(msg, "array: encountered end-of-file"))          return Hint::ArrayClose;
		if (has(msg, "inline table:")
			&& (has(msg, "end-of-file") || has(msg, "closing '}'"))) return Hint::InlineClose;
		if (has(msg, "table header: expected ']'"))                 return Hint::HeaderClose;
		if (has(msg, "between") && (has(msg, "date") || has(msg, "time"))) return Hint::InvalidDate;

		return Hint::None;
	}
}
