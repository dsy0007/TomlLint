// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// StrictCheck.h - TOML 1.1 전용 문법 탐지 (TOML 1.0 엄격 모드용)
//
// toml++ v3.5.x 는 TOML 1.1.0 기준이라 아래 문법을 항상 허용한다.
// 1.0 엄격 모드에서는 이 스캐너가 찾아낸 위치를 오류로 보고한다.
//   1) 인라인 테이블 { } 안의 줄바꿈
//   2) 인라인 테이블의 마지막 쉼표   { a = 1, }
//   3) 문자열 이스케이프 \e, \xHH
//   4) 초를 생략한 시간              07:32, 1979-05-27T07:32Z
//
// 순수 C++17 (Windows 의존성 없음) → 단위 테스트 가능
#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace tomllint
{
	enum class StrictKind { None, InlineNewline, InlineTrailingComma, EscapeE, EscapeX, TimeNoSeconds };

	struct StrictIssue
	{
		StrictKind kind = StrictKind::None;
		uint32_t line = 0;   // 1-based
		uint32_t col  = 0;   // 1-based, code point 단위 (toml++ 와 동일)
		explicit operator bool() const { return kind != StrictKind::None; }
	};

	namespace detail
	{
		inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
		inline bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
		inline bool isBareKeyChar(char c) { return isAlpha(c) || isDigit(c) || c == '_' || c == '-'; }
		inline bool isValueTokChar(char c) { return isBareKeyChar(c) || c == ':' || c == '.' || c == '+'; }

		struct Frame { char type; char lastSig; size_t lastSigPos; };

		class Scanner
		{
		public:
			explicit Scanner(std::string_view s) : s_(s) {}

			StrictIssue run()
			{
				while (i_ < s_.size() && !found_)
					step();
				return issue_;
			}

		private:
			std::string_view s_;
			size_t i_ = 0;
			size_t lineStart_ = 0;
			uint32_t line_ = 1;
			bool atLineStart_ = true;
			std::vector<Frame> stack_;
			bool found_ = false;
			StrictIssue issue_;

			char at(size_t k) const { return k < s_.size() ? s_[k] : '\0'; }

			// pos 의 (line, col) 계산 - pos 는 현재 줄(lineStart_) 이후여야 함
			void report(StrictKind k, size_t pos)
			{
				uint32_t col = 1;
				for (size_t p = lineStart_; p < pos && p < s_.size(); ++p)
					if ((static_cast<unsigned char>(s_[p]) & 0xC0) != 0x80) ++col;
				issue_ = { k, line_, col };
				found_ = true;
			}

			void newline()
			{
				++line_;
				lineStart_ = i_ + 1;
				atLineStart_ = true;
			}

			void markSig(char c, size_t pos)
			{
				if (!stack_.empty()) { stack_.back().lastSig = c; stack_.back().lastSigPos = pos; }
			}

			// 문자열 내부 처리 (escape 검사 포함). i_ 는 여는 따옴표 위치.
			void scanString()
			{
				const char q = s_[i_];
				const size_t startPos = i_;
				const bool multi = at(i_ + 1) == q && at(i_ + 2) == q;
				const bool basic = q == '"';
				i_ += multi ? 3 : 1;

				while (i_ < s_.size())
				{
					const char c = s_[i_];
					if (basic && c == '\\')
					{
						const char n = at(i_ + 1);
						if (n == 'e') { report(StrictKind::EscapeE, i_); return; }
						if (n == 'x') { report(StrictKind::EscapeX, i_); return; }
						if (n == '\n') { ++i_; newline(); ++i_; continue; }
						if (n == '\r' && at(i_ + 2) == '\n') { i_ += 2; newline(); ++i_; continue; }
						i_ += 2;
						continue;
					}
					if (c == '\n')
					{
						if (!multi) return;   // 닫히지 않은 문자열 - toml++ 가 보고
						newline();
						++i_;
						continue;
					}
					if (c == q)
					{
						if (!multi) { ++i_; break; }
						if (at(i_ + 1) == q && at(i_ + 2) == q)
						{
							i_ += 3;
							for (int extra = 0; extra < 2 && at(i_) == q; ++extra) ++i_;   // """" / """""
							break;
						}
					}
					++i_;
				}
				markSig('"', startPos);
			}

			// [table] / [[array]] 헤더 - 줄 끝 또는 닫는 괄호까지 건너뜀
			void scanHeader()
			{
				while (i_ < s_.size() && s_[i_] != '\n')
				{
					const char c = s_[i_];
					if (c == '"' || c == '\'') { scanString(); if (found_) return; continue; }
					if (c == ']') { ++i_; if (at(i_) == ']') ++i_; return; }
					++i_;
				}
			}

			void scanValueToken()
			{
				const size_t start = i_;
				while (i_ < s_.size() && isValueTokChar(s_[i_])) ++i_;
				const std::string_view tok = s_.substr(start, i_ - start);
				// 날짜/시간: 첫 ':' 는 항상 시간부(HH:MM) - 그 뒤 3번째 문자가 ':' 여야 초 포함
				const size_t c1 = tok.find(':');
				if (c1 != std::string_view::npos && c1 >= 2 && isDigit(tok[0]))
				{
					if (c1 + 3 >= tok.size() || tok[c1 + 3] != ':')
						report(StrictKind::TimeNoSeconds, start + c1 - 2);
				}
				markSig('0', start);
			}

			void step()
			{
				const char c = s_[i_];

				if (c == '\n')
				{
					if (!stack_.empty() && stack_.back().type == '{')
					{
						report(StrictKind::InlineNewline, i_ > lineStart_ && s_[i_ - 1] == '\r' ? i_ - 1 : i_);
						return;
					}
					newline();
					++i_;
					return;
				}
				if (c == ' ' || c == '\t' || c == '\r') { ++i_; return; }
				if (c == '#')
				{
					while (i_ < s_.size() && s_[i_] != '\n') ++i_;
					return;
				}

				const bool lineStart = atLineStart_;
				atLineStart_ = false;

				if (c == '"' || c == '\'') { scanString(); return; }

				if (c == '[' && stack_.empty() && lineStart) { scanHeader(); return; }

				if (c == '[' || c == '{')
				{
					markSig(c, i_);
					stack_.push_back({ c, c, i_ });
					++i_;
					return;
				}
				if (c == ']' || c == '}')
				{
					if (!stack_.empty())
					{
						const Frame f = stack_.back();
						if (c == '}' && f.type == '{' && f.lastSig == ',')
						{
							report(StrictKind::InlineTrailingComma, f.lastSigPos);
							return;
						}
						stack_.pop_back();
					}
					markSig(c, i_);
					++i_;
					return;
				}
				if (isDigit(c)) { scanValueToken(); return; }
				if (isBareKeyChar(c))
				{
					const size_t start = i_;
					while (i_ < s_.size() && isBareKeyChar(s_[i_])) ++i_;
					markSig('a', start);
					return;
				}
				markSig(c, i_);
				++i_;
			}
		};
	}

	// 첫 번째 TOML 1.1 전용 문법 위치 반환 (없으면 kind == None)
	inline StrictIssue findToml11Syntax(std::string_view src)
	{
		if (src.size() >= 3 && static_cast<unsigned char>(src[0]) == 0xEF
			&& static_cast<unsigned char>(src[1]) == 0xBB && static_cast<unsigned char>(src[2]) == 0xBF)
			src.remove_prefix(3);
		return detail::Scanner(src).run();
	}
}
