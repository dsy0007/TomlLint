// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// Formatter.h - TOML 텍스트 정렬 포맷터 (1단계)
//
// 원본 텍스트를 줄 단위로 다루며 주석/키 순서/값 표기를 보존한다.
//   - '=' 세로 정렬 (연속된 키-값 블록 단위, 빈 줄/테이블 헤더에서 블록 분리)
//   - 줄 끝 주석 세로 정렬
//   - 공백 정규화: key = value, [a.b], [1, 2], { a = 1 }
//   - 줄 끝 공백 제거, 연속 빈 줄 1줄로, 테이블 헤더 앞 빈 줄 1줄
//   - (옵션) 하위 테이블 들여쓰기
// 여러 줄 문자열 / 여러 줄 배열의 내용은 손대지 않는다 (verbatim).
// 문법 오류가 없는 문서만 입력으로 가정 → 호출 측에서 결과의 의미 동등성을 반드시 검증할 것.
//
// 순수 C++17 (Windows 의존성 없음) → 단위 테스트 가능
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace tomllint
{
	struct FormatOptions
	{
		bool alignEntries     = true;   // '=' 세로 정렬
		bool alignComments    = true;   // 줄 끝 주석 세로 정렬
		bool normalizeSpacing = true;   // 키/값/헤더 공백 정규화
		bool trimTrailing     = true;   // 줄 끝 공백 제거
		bool blankLines       = true;   // 연속 빈 줄 축소 + 헤더 앞 빈 줄
		bool indentTables     = false;  // 하위 테이블 들여쓰기
		int  indentWidth      = 2;
		int  alignMaxKeyWidth = 40;     // 이보다 긴 키는 정렬 대상에서 제외
		int  commentGap       = 2;      // 값과 줄 끝 주석 사이 최소 공백
		int  commentMaxColumn = 80;     // 본문이 이 열을 넘는 줄은 주석 정렬에서 제외 (긴 줄 하나가 전체를 밀지 않도록)
		int  tabWidth         = 4;      // 표시 폭 계산용
		std::string eol       = "\n";
		int  firstLine        = 0;      // 포맷 범위 (0-based, 포함). -1 = 문서 끝
		int  lastLine         = -1;
		bool rangeSingleGroup = false;  // 범위 전체를 하나의 정렬 그룹으로 (빈 줄/헤더 무시) - 선택 영역 정렬용
	};

	namespace fmt
	{
		// ---------------------------------------------------------------
		// 표시 폭 (동아시아 전각 문자 = 2칸)
		// ---------------------------------------------------------------
		inline bool isWide(uint32_t cp)
		{
			return (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) ||
			       (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) ||
			       (cp >= 0xFE30 && cp <= 0xFE4F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
			       (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x20000 && cp <= 0x3FFFD);
		}

		inline int displayWidth(std::string_view s, int tabWidth, int startCol = 0)
		{
			int col = startCol;
			for (size_t i = 0; i < s.size();)
			{
				const unsigned char c = static_cast<unsigned char>(s[i]);
				uint32_t cp = c;
				size_t n = 1;
				if (c >= 0xF0)      { n = 4; cp = c & 0x07; }
				else if (c >= 0xE0) { n = 3; cp = c & 0x0F; }
				else if (c >= 0xC0) { n = 2; cp = c & 0x1F; }
				for (size_t k = 1; k < n && i + k < s.size(); ++k)
					cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
				i += n;
				if (cp == '\t') col += tabWidth - (col % tabWidth);
				else col += isWide(cp) ? 2 : 1;
			}
			return col - startCol;
		}

		inline bool isWs(char c) { return c == ' ' || c == '\t'; }

		inline std::string_view rtrim(std::string_view s)
		{
			while (!s.empty() && (isWs(s.back()) || s.back() == '\r')) s.remove_suffix(1);
			return s;
		}
		inline std::string_view ltrim(std::string_view s)
		{
			while (!s.empty() && isWs(s.front())) s.remove_prefix(1);
			return s;
		}
		inline std::string_view trim(std::string_view s) { return ltrim(rtrim(s)); }

		// 한 줄 안의 일반 문자열("..." / '...') 끝 위치 반환 (닫는 따옴표 다음)
		inline size_t skipInlineString(std::string_view s, size_t i)
		{
			const char q = s[i];
			for (size_t k = i + 1; k < s.size(); ++k)
			{
				if (q == '"' && s[k] == '\\') { ++k; continue; }
				if (s[k] == q) return k + 1;
			}
			return s.size();
		}

		// ---------------------------------------------------------------
		// 줄 간 상태 (여러 줄 문자열 / 열린 괄호)
		// ---------------------------------------------------------------
		struct ScanState
		{
			int ml = 0;      // 0: 없음, 1: """ 내부, 2: ''' 내부
			int depth = 0;   // 열린 [ { 개수 (값 컨텍스트)
			bool inside() const { return ml != 0 || depth > 0; }
		};

		// line[from..] 을 스캔하며 상태 갱신. 주석 시작 위치 반환(없으면 npos).
		inline size_t scan(std::string_view line, size_t from, ScanState& st)
		{
			size_t i = from;
			while (i < line.size())
			{
				const char c = line[i];
				if (st.ml == 1)
				{
					if (c == '\\') { i += 2; continue; }
					if (line.compare(i, 3, "\"\"\"") == 0)
					{
						i += 3;
						for (int e = 0; e < 2 && i < line.size() && line[i] == '"'; ++e) ++i;
						st.ml = 0;
						continue;
					}
					++i;
					continue;
				}
				if (st.ml == 2)
				{
					if (line.compare(i, 3, "'''") == 0)
					{
						i += 3;
						for (int e = 0; e < 2 && i < line.size() && line[i] == '\''; ++e) ++i;
						st.ml = 0;
						continue;
					}
					++i;
					continue;
				}
				if (c == '#') return i;
				if (c == '"' || c == '\'')
				{
					if (line.compare(i, 3, c == '"' ? "\"\"\"" : "'''") == 0)
					{
						st.ml = c == '"' ? 1 : 2;
						i += 3;
						continue;
					}
					i = skipInlineString(line, i);
					continue;
				}
				if (c == '[' || c == '{') ++st.depth;
				else if ((c == ']' || c == '}') && st.depth > 0) --st.depth;
				++i;
			}
			return std::string_view::npos;
		}

		// ---------------------------------------------------------------
		// 키 정규화: 공백 제거 후 '.' 로 결합 ( a . "b c" → a."b c" )
		// ---------------------------------------------------------------
		inline std::string normalizeKey(std::string_view k, int* segments = nullptr)
		{
			std::string out;
			int segs = 0;
			size_t i = 0;
			while (i < k.size())
			{
				const char c = k[i];
				if (isWs(c)) { ++i; continue; }
				if (c == '.') { out += '.'; ++i; continue; }
				if (c == '"' || c == '\'')
				{
					const size_t e = skipInlineString(k, i);
					out.append(k.substr(i, e - i));
					++segs;
					i = e;
					continue;
				}
				size_t e = i;
				while (e < k.size() && !isWs(k[e]) && k[e] != '.' && k[e] != '"' && k[e] != '\'') ++e;
				out.append(k.substr(i, e - i));
				++segs;
				i = e;
			}
			if (segments) *segments = segs;
			return out;
		}

		// ---------------------------------------------------------------
		// 한 줄 값 정규화: [1, 2]  { a = 1, b = 2 }  key = value
		// ---------------------------------------------------------------
		struct Tok { char kind; std::string_view text; bool wsBefore; };   // kind: p(punct) a(atom) s(string)

		inline std::vector<Tok> tokenizeValue(std::string_view v)
		{
			std::vector<Tok> t;
			size_t i = 0;
			bool ws = false;
			while (i < v.size())
			{
				const char c = v[i];
				if (isWs(c)) { ws = true; ++i; continue; }
				if (c == '[' || c == ']' || c == '{' || c == '}' || c == ',' || c == '=')
				{
					t.push_back({ 'p', v.substr(i, 1), ws });
					++i;
				}
				else if (c == '"' || c == '\'')
				{
					size_t e;
					const char* tq = c == '"' ? "\"\"\"" : "'''";
					if (v.compare(i, 3, tq) == 0)
					{
						const size_t close = v.find(tq, i + 3);
						e = close == std::string_view::npos ? v.size() : close + 3;
						while (e < v.size() && v[e] == c) ++e;
					}
					else e = skipInlineString(v, i);
					t.push_back({ 's', v.substr(i, e - i), ws });
					i = e;
				}
				else
				{
					size_t e = i;
					while (e < v.size() && !isWs(v[e]) && std::string_view("[]{},=\"'").find(v[e]) == std::string_view::npos) ++e;
					t.push_back({ 'a', v.substr(i, e - i), ws });
					i = e;
				}
				ws = false;
			}
			return t;
		}

		inline std::string normalizeValue(std::string_view v)
		{
			const std::vector<Tok> t = tokenizeValue(v);
			std::string out;
			for (size_t i = 0; i < t.size(); ++i)
			{
				const Tok& cur = t[i];
				if (i > 0)
				{
					const Tok& prev = t[i - 1];
					const char p = prev.kind == 'p' ? prev.text[0] : 0;
					const char c = cur.kind == 'p' ? cur.text[0] : 0;
					bool space;
					if (c == ',')                          space = false;
					else if (p == ',')                     space = c != ']';
					else if (p == '[')                     space = false;
					else if (c == ']')                     space = false;
					else if (p == '{')                     space = c != '}';
					else if (c == '}')                     space = p != '{';
					else if (p == '=' || c == '=')         space = true;
					else                                   space = cur.wsBefore;   // atom/string 인접: 원본 유지 (날짜 시간 사이 공백 등)
					if (space) out += ' ';
				}
				out.append(cur.text);
			}
			return out;
		}

		// ---------------------------------------------------------------
		// 줄 분류
		// ---------------------------------------------------------------
		enum class Kind { Blank, Comment, Header, KV, KVMulti, Cont };

		struct Line
		{
			Kind kind = Kind::Blank;
			bool inRange = true;
			std::string raw;            // 원본 (\r 제외)
			std::string indent;         // 원래 들여쓰기
			std::string key;            // KV: 원본 키 텍스트 / Header: 괄호 안 텍스트
			std::string sep;            // KV: 원본 "  =  "
			std::string value;          // KV: 값 / KVMulti: 값 시작부터 줄 끝까지
			std::string comment;        // '#' 부터 (rtrim)
			std::string gap;            // 값과 주석 사이 원본 공백
			bool arrayHeader = false;
			bool startsInString = false;
			bool endsInString = false;
			int  headerDepth = 0;       // Header: 키 세그먼트 수
			// 출력용
			std::string outIndent;
			std::string outContent;     // 주석 제외 본문
			int  group = -1;
		};

		inline std::vector<Line> parseLines(std::string_view src)
		{
			std::vector<Line> lines;
			ScanState st;
			size_t pos = 0;
			while (pos <= src.size())
			{
				size_t nl = src.find('\n', pos);
				const bool last = nl == std::string_view::npos;
				if (last) nl = src.size();
				std::string_view raw = src.substr(pos, nl - pos);
				if (!raw.empty() && raw.back() == '\r') raw.remove_suffix(1);

				Line L;
				L.raw = std::string(raw);
				L.startsInString = st.ml != 0;

				if (st.inside())
				{
					L.kind = Kind::Cont;
					scan(raw, 0, st);
				}
				else
				{
					size_t i = 0;
					while (i < raw.size() && isWs(raw[i])) ++i;
					L.indent = std::string(raw.substr(0, i));
					const std::string_view body = raw.substr(i);

					if (body.empty()) L.kind = Kind::Blank;
					else if (body[0] == '#') { L.kind = Kind::Comment; L.comment = std::string(rtrim(body)); }
					else if (body[0] == '[')
					{
						L.kind = Kind::Header;
						L.arrayHeader = body.size() > 1 && body[1] == '[';
						size_t k = L.arrayHeader ? 2 : 1;
						const size_t keyStart = k;
						while (k < body.size() && body[k] != ']')
							k = (body[k] == '"' || body[k] == '\'') ? skipInlineString(body, k) : k + 1;
						L.key = std::string(body.substr(keyStart, k - keyStart));
						k += L.arrayHeader ? 2 : 1;
						std::string_view rest = body.substr(std::min(k, body.size()));
						const size_t h = rest.find('#');
						if (h != std::string_view::npos)
						{
							L.gap = std::string(rest.substr(0, h));
							L.comment = std::string(rtrim(rest.substr(h)));
						}
						normalizeKey(L.key, &L.headerDepth);
					}
					else
					{
						// key = value
						size_t k = 0;
						while (k < body.size() && body[k] != '=')
							k = (body[k] == '"' || body[k] == '\'') ? skipInlineString(body, k) : k + 1;
						size_t keyEnd = k;
						while (keyEnd > 0 && isWs(body[keyEnd - 1])) --keyEnd;
						size_t vs = k + 1;
						while (vs < body.size() && isWs(body[vs])) ++vs;
						L.key = std::string(body.substr(0, keyEnd));
						L.sep = std::string(body.substr(keyEnd, vs - keyEnd));

						ScanState s2 = st;
						const size_t cpos = scan(body, vs, s2);
						if (s2.inside())
						{
							L.kind = Kind::KVMulti;
							L.value = std::string(body.substr(vs));   // 주석 포함 verbatim
						}
						else
						{
							L.kind = Kind::KV;
							std::string_view val = body.substr(vs, (cpos == std::string_view::npos ? body.size() : cpos) - vs);
							const std::string_view valTrim = rtrim(val);
							L.value = std::string(valTrim);
							if (cpos != std::string_view::npos)
							{
								L.gap = std::string(val.substr(valTrim.size()));
								L.comment = std::string(rtrim(body.substr(cpos)));
							}
						}
						st = s2;
					}
				}
				L.endsInString = st.ml != 0;
				lines.push_back(std::move(L));
				if (last) break;
				pos = nl + 1;
			}
			return lines;
		}
	}

	// =======================================================================
	// 포맷 실행
	// =======================================================================
	inline std::string formatToml(std::string_view src, const FormatOptions& o)
	{
		using namespace fmt;

		const bool endsWithNewline = !src.empty() && src.back() == '\n';
		std::vector<Line> lines = parseLines(src);
		if (endsWithNewline && !lines.empty() && lines.back().raw.empty() && lines.back().kind == Kind::Blank)
			lines.pop_back();   // 마지막 개행 뒤의 빈 "줄"

		const int n = static_cast<int>(lines.size());
		const int first = std::max(0, o.firstLine);
		const int lastL = o.lastLine < 0 ? n - 1 : std::min(o.lastLine, n - 1);
		for (int i = 0; i < n; ++i)
			lines[i].inRange = i >= first && i <= lastL;

		// ---- 1) 들여쓰기 / 본문 ------------------------------------------------
		int tableDepth = 0;
		for (Line& L : lines)
		{
			if (L.kind == Kind::Header) tableDepth = std::max(0, L.headerDepth - 1);
			if (!L.inRange) continue;

			if (o.indentTables && L.kind != Kind::Cont && L.kind != Kind::Blank)
				L.outIndent = std::string(static_cast<size_t>(tableDepth * o.indentWidth), ' ');
			else
				L.outIndent = L.indent;

			switch (L.kind)
			{
			case Kind::Header:
				if (o.normalizeSpacing)
					L.outContent = (L.arrayHeader ? "[[" : "[") + normalizeKey(L.key) + (L.arrayHeader ? "]]" : "]");
				else
				{
					std::string_view r = trim(L.raw);
					if (!L.comment.empty()) r = r.substr(0, r.size() - L.comment.size() - L.gap.size());
					L.outContent = std::string(rtrim(r));
				}
				break;
			case Kind::KV:
			case Kind::KVMulti:
			{
				const std::string key = o.normalizeSpacing ? normalizeKey(L.key) : L.key;
				L.key = key;   // 정렬 폭 계산용
				if (L.kind == Kind::KV)
					L.value = o.normalizeSpacing ? normalizeValue(L.value) : L.value;
				else if (o.trimTrailing && !L.endsInString)
					L.value = std::string(rtrim(L.value));
				break;
			}
			default:
				break;
			}
		}

		// ---- 2) '=' 정렬 그룹 --------------------------------------------------
		// 그룹 = 범위 안에서 빈 줄/헤더로 끊기지 않는 연속 구간 (rangeSingleGroup 이면 범위 전체가 한 그룹)
		int gid = 0;
		bool open = false;
		for (Line& L : lines)
		{
			const bool breaks = !L.inRange || (!o.rangeSingleGroup && (L.kind == Kind::Blank || L.kind == Kind::Header));
			if (breaks) { if (open) { ++gid; open = false; } continue; }
			L.group = gid;
			open = true;
		}
		const int groups = gid + 1;

		std::vector<int> keyCol(static_cast<size_t>(groups), 0);
		if (o.alignEntries)
			for (const Line& L : lines)
				if (L.group >= 0 && (L.kind == Kind::KV || L.kind == Kind::KVMulti))
				{
					const int kw = displayWidth(L.key, o.tabWidth);
					if (kw > o.alignMaxKeyWidth) continue;
					const int col = displayWidth(L.outIndent, o.tabWidth) + kw;
					keyCol[static_cast<size_t>(L.group)] = std::max(keyCol[static_cast<size_t>(L.group)], col);
				}

		for (Line& L : lines)
		{
			if (!L.inRange || (L.kind != Kind::KV && L.kind != Kind::KVMulti)) continue;
			std::string sep;
			if (o.alignEntries || o.normalizeSpacing)
			{
				int pad = 0;
				if (o.alignEntries && L.group >= 0)
				{
					const int kw = displayWidth(L.key, o.tabWidth);
					if (kw <= o.alignMaxKeyWidth)
						pad = keyCol[static_cast<size_t>(L.group)] - (displayWidth(L.outIndent, o.tabWidth) + kw);
				}
				sep = std::string(static_cast<size_t>(std::max(0, pad)), ' ') + " = ";
			}
			else
				sep = L.sep;
			L.outContent = L.key + sep + L.value;
		}

		// ---- 3) 줄 끝 주석 정렬 ------------------------------------------------
		std::vector<int> commentCol(static_cast<size_t>(groups), 0);
		if (o.alignComments)
			for (const Line& L : lines)
				if (L.group >= 0 && L.kind == Kind::KV && !L.comment.empty())
				{
					const int w = displayWidth(L.outIndent + L.outContent, o.tabWidth);
					if (w + o.commentGap > o.commentMaxColumn) continue;
					commentCol[static_cast<size_t>(L.group)] = std::max(commentCol[static_cast<size_t>(L.group)], w + o.commentGap);
				}

		// ---- 4) 줄 조립 ---------------------------------------------------------
		std::vector<std::string> out;
		std::vector<char> outKind;   // 'b' blank, 'c' comment, 'h' header, 'x' other, 'v' verbatim(범위 밖)
		out.reserve(lines.size());
		for (const Line& L : lines)
		{
			if (!L.inRange) { out.push_back(L.raw); outKind.push_back('v'); continue; }

			std::string s;
			char k = 'x';
			switch (L.kind)
			{
			case Kind::Blank:
				s = o.trimTrailing ? std::string() : L.raw;
				k = 'b';
				break;
			case Kind::Comment:
				s = L.outIndent + L.comment;
				k = 'c';
				break;
			case Kind::Cont:
				s = (o.trimTrailing && !L.startsInString && !L.endsInString) ? std::string(rtrim(L.raw)) : L.raw;
				break;
			case Kind::KVMulti:
				s = L.outIndent + L.outContent;
				break;
			case Kind::Header:
			case Kind::KV:
			{
				s = L.outIndent + L.outContent;
				k = L.kind == Kind::Header ? 'h' : 'x';
				if (!L.comment.empty())
				{
					if (o.alignComments && L.kind == Kind::KV && L.group >= 0)
					{
						const int w = displayWidth(s, o.tabWidth);
						const int col = commentCol[static_cast<size_t>(L.group)];
						s.append(static_cast<size_t>(col > w ? col - w : o.commentGap), ' ');
					}
					else if (o.normalizeSpacing || o.alignComments)
						s.append(static_cast<size_t>(o.commentGap), ' ');
					else
						s += L.gap;
					s += L.comment;
				}
				break;
			}
			}
			out.push_back(std::move(s));
			outKind.push_back(k);
		}

		// ---- 5) 빈 줄 정리 ------------------------------------------------------
		if (o.blankLines)
		{
			std::vector<std::string> o2;
			std::vector<char> k2;
			auto lastContentIsBlank = [&]() { return !k2.empty() && k2.back() == 'b'; };
			for (size_t i = 0; i < out.size(); ++i)
			{
				const char k = outKind[i];
				if (k == 'b')
				{
					if (k2.empty() || lastContentIsBlank()) continue;   // 파일 시작 빈 줄 / 연속 빈 줄 제거
				}
				if (k == 'h' && !k2.empty())
				{
					// 헤더 바로 위에 붙은 주석 블록 앞에 빈 줄 1개 보장
					size_t j = k2.size();
					while (j > 0 && k2[j - 1] == 'c') --j;
					if (j > 0 && k2[j - 1] != 'b' && k2[j - 1] != 'v')
					{
						o2.insert(o2.begin() + static_cast<std::ptrdiff_t>(j), std::string());
						k2.insert(k2.begin() + static_cast<std::ptrdiff_t>(j), 'b');
					}
				}
				o2.push_back(out[i]);
				k2.push_back(k);
			}
			while (!k2.empty() && k2.back() == 'b') { o2.pop_back(); k2.pop_back(); }   // 파일 끝 빈 줄 제거
			out.swap(o2);
		}

		// ---- 6) 결합 ------------------------------------------------------------
		std::string result;
		for (size_t i = 0; i < out.size(); ++i)
		{
			result += out[i];
			if (i + 1 < out.size() || endsWithNewline) result += o.eol;
		}
		return result;
	}
}
