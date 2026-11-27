// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// TomlLint - Notepad++ plugin: offline TOML syntax checker
// Parser : toml++ v3.5.1 (header-only, vendored) - TOML v1.1.0
// Extras : TOML 1.0 strict mode (StrictCheck.h), fix hints (Hints.h), UI language ko/en,
//          formatter / alignment (Formatter.h, verified by Equivalent.h)

#define TOML_EXCEPTIONS 0          // parse_result 기반 오류 처리 (예외 미사용)
#define TOML_ENABLE_FORMATTERS 0   // 직렬화 기능 제외 → DLL 크기 축소
#define TOML_HEADER_ONLY 1
#include "toml.hpp"
#include "StrictCheck.h"
#include "Hints.h"
#include "Formatter.h"
#include "Equivalent.h"
#include "SettingsToml.h"
#include "version.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlwapi.h>
#include <string>
#include <string_view>
#include <algorithm>

#include "PluginInterface.h"

using tomllint::Hint;
using tomllint::StrictKind;

// ===========================================================================
// 전역 상태
// ===========================================================================
static const wchar_t PLUGIN_NAME[] = L"TOML Lint";
static const wchar_t CFG_FILE[]       = L"TomlLint.toml";
static const wchar_t LEGACY_INI_FILE[] = L"TomlLint.ini";   // v1.2 이하 설정 (자동 이전)

static HINSTANCE g_hInst = nullptr;
static NppData   g_npp{};
static bool      g_ready = false;

using tomllint::Lang;
using Settings = tomllint::Config;   // SettingsToml.h

static Settings     g_set;
static std::wstring g_cfgPath;
static std::wstring g_cfgError;      // 시작 시 설정 파일 오류 (NPPN_READY 에서 표시)
static bool         g_ko = false;  // 현재 UI 언어 (Auto 해석 결과)

static int      g_indicator = 9;              // NPPM_ALLOCATEINDICATOR 실패 시 fallback
static int      g_annotBase[2] = { -1, -1 };  // view별 annotation extended style
static UINT_PTR g_timer = 0;

// ===========================================================================
// 다국어 문자열 (ko / en)
// ===========================================================================
enum Str
{
	// 메뉴
	M_CHECK, M_CLEAR, M_REALTIME, M_ONSAVE, M_ONACTIVATE, M_STRICT, M_HINTS,
	M_ANNOT, M_UNDERLINE, M_STATUS, M_STATUSDETAIL, M_SETTINGS, M_ABOUT,
	M_FORMAT, M_FORMAT_ONSAVE, M_ALIGN_EQ, M_ALIGN_COMMENT,
	// 메시지
	S_OK_STATUS, S_OK_BOX, S_ERR_BOX_TITLE, S_HINT, S_NOT_TOML, S_ABOUT,
	// strict
	S_STRICT_INLINE_NL, S_STRICT_INLINE_COMMA, S_STRICT_ESC_E, S_STRICT_ESC_X, S_STRICT_TIME, S_STRICT_HINT,
	// formatter
	S_FMT_SYNTAX, S_FMT_NOCHANGE, S_FMT_DONE, S_FMT_VERIFY,
	S_CFG_ERROR,
	STR_COUNT
};

static const wchar_t* const TXT[STR_COUNT][2] = // { 한국어, English }
{
	{ L"TOML 문법 검사 실행",                     L"Check TOML syntax" },
	{ L"오류 표시 지우기",                         L"Clear error markers" },
	{ L"입력 중 실시간 검사",                      L"Check while typing" },
	{ L"저장 시 검사",                             L"Check on save" },
	{ L"파일 열기/탭 전환 시 검사",                L"Check on open / tab switch" },
	{ L"TOML 1.0 엄격 모드 (1.1 문법 오류 처리)",  L"TOML 1.0 strict mode (reject 1.1 syntax)" },
	{ L"오류 해결 힌트 표시",                      L"Show fix hints" },
	{ L"인라인 오류 메시지 표시",                  L"Show inline error message" },
	{ L"오류 위치 밑줄 표시",                      L"Underline error position" },
	{ L"상태바에 결과 표시",                       L"Show result in status bar" },
	{ L"상태바에 상세 메시지 표시",                L"Detailed status bar message" },
	{ L"설정 파일 열기 (TomlLint.toml)",           L"Open settings file (TomlLint.toml)" },
	{ L"정보",                                     L"About" },
	{ L"TOML 포맷 ('=' 정렬)",                     L"Format TOML (align '=')" },
	{ L"저장 시 자동 포맷",                        L"Format on save" },
	{ L"포맷: '=' 세로 정렬",                      L"Format: align '='" },
	{ L"포맷: 줄 끝 주석 세로 정렬",               L"Format: align trailing comments" },

	{ L"문법 오류 없음",                           L"No syntax errors" },
	{ L"TOML 문법 오류가 없습니다.",               L"No TOML syntax errors found." },
	{ L"TOML 문법 오류",                           L"TOML syntax error" },
	{ L"힌트",                                     L"Hint" },
	{ L"현재 파일은 TOML 검사 대상이 아닙니다. 그래도 검사할까요?",
	  L"The current file is not recognized as TOML. Check it anyway?" },
	{ L"TOML Lint " TOMLLINT_VERSION_W L"\n\n"
	  L"오프라인 TOML 문법 검사 / 정렬 플러그인\n"
	  L"Parser: toml++ v3.5.1 (MIT, 내장) - TOML v1.1.0\n"
	  L"License: GPL-2.0-or-later  |  github.com/dsy0007/TomlLint\n"
	  L"TOML 1.0 엄격 모드 지원\n\n"
	  L"- 검사: Ctrl+Alt+Shift+T / 포맷: Ctrl+Alt+Shift+A\n"
	  L"- 설정: '설정 파일 열기 (TomlLint.toml)'",
	  L"TOML Lint " TOMLLINT_VERSION_W L"\n\n"
	  L"Offline TOML syntax checker / formatter\n"
	  L"Parser: toml++ v3.5.1 (MIT, bundled) - TOML v1.1.0\n"
	  L"License: GPL-2.0-or-later  |  github.com/dsy0007/TomlLint\n"
	  L"Supports TOML 1.0 strict mode\n\n"
	  L"- Check: Ctrl+Alt+Shift+T / Format: Ctrl+Alt+Shift+A\n"
	  L"- Settings: 'Open settings file (TomlLint.toml)'" },

	{ L"[TOML 1.0] 인라인 테이블 { } 안에서는 줄바꿈 불가",  L"[TOML 1.0] Newlines are not allowed inside inline tables" },
	{ L"[TOML 1.0] 인라인 테이블의 마지막 쉼표 불가",        L"[TOML 1.0] Trailing comma is not allowed in inline tables" },
	{ L"[TOML 1.0] \\e 이스케이프 미지원 (\\u001B 사용)",     L"[TOML 1.0] \\e escape is not supported (use \\u001B)" },
	{ L"[TOML 1.0] \\xHH 이스케이프 미지원 (\\u00HH 사용)",   L"[TOML 1.0] \\xHH escape is not supported (use \\u00HH)" },
	{ L"[TOML 1.0] 시간의 초(:SS) 생략 불가 (HH:MM:SS)",     L"[TOML 1.0] Seconds are required in times (HH:MM:SS)" },
	{ L"TOML 1.1 환경이면 메뉴에서 'TOML 1.0 엄격 모드' 해제", L"If you target TOML 1.1, turn off 'TOML 1.0 strict mode'" },

	{ L"문법 오류가 있어 포맷할 수 없습니다. 오류를 먼저 수정하세요.", L"Cannot format: fix the syntax error first." },
	{ L"포맷: 변경 사항 없음",                      L"Format: no changes" },
	{ L"포맷 완료",                                 L"Formatted" },
	{ L"포맷 결과의 값이 원본과 달라 적용하지 않았습니다.\n(플러그인 버그 가능성 - 해당 TOML 내용을 알려 주세요)",
	  L"Formatting was NOT applied: the result did not match the original values.\n(Possible plugin bug - please report this TOML)" },
	{ L"설정 파일에 문법 오류가 있어 이전 설정을 유지합니다.\n\n",  L"The settings file has a syntax error. Previous settings are kept.\n\n" },
};

static const wchar_t* const HINT_TXT[(int)Hint::Count][2] =
{
	{ L"", L"" },
	{ L"불리언은 소문자만 허용: true / false",                         L"Booleans must be lowercase: true / false" },
	{ L"TOML에는 null이 없음 → 키를 삭제하거나 \"\" 같은 기본값 사용", L"TOML has no null → remove the key or use a default such as \"\"" },
	{ L"yes/no/on/off는 불리언이 아님 → true / false 사용",            L"yes/no/on/off are not booleans → use true / false" },
	{ L"문자열 값은 따옴표로 감싸야 함 → \"값\" 또는 '값'",              L"String values must be quoted → \"value\" or 'value'" },
	{ L"문자열 따옴표가 닫히지 않음 (여러 줄은 \"\"\" ... \"\"\" 사용)",   L"Unclosed string (use \"\"\" ... \"\"\" for multi-line text)" },
	{ L"같은 키/테이블을 두 번 정의할 수 없음",                         L"A key/table cannot be defined twice" },
	{ L"키-값 구분자는 ':' 가 아니라 '='",                              L"Use '=' (not ':') between key and value" },
	{ L"공백/특수문자가 있는 키는 따옴표로 감싸기: \"my key\" = 1",     L"Quote keys containing spaces/special chars: \"my key\" = 1" },
	{ L"한 줄에는 키-값 하나만 작성",                                   L"Only one key/value pair per line" },
	{ L"'=' 뒤에 값이 필요",                                            L"A value is required after '='" },
	{ L"정수 앞자리 0 불가 (8진수는 0o17 형식)",                        L"Leading zeros are not allowed (octal: 0o17)" },
	{ L"\"...\" 안의 \\ 는 이스케이프 → 경로는 '...'(리터럴) 또는 \\\\ 사용", L"\\ starts an escape in \"...\" → use '...' (literal) or \\\\ for paths" },
	{ L"배열의 ']' 또는 요소 사이 쉼표 누락",                           L"Missing ']' or a comma between array elements" },
	{ L"인라인 테이블의 '}' 또는 쉼표 누락",                            L"Missing '}' or a comma in the inline table" },
	{ L"테이블 헤더의 ']' 누락: [table] / [[array]]",                   L"Missing ']' in table header: [table] / [[array]]" },
	{ L"존재하지 않는 날짜/시간 값",                                    L"Date/time value out of range" },
};

static const wchar_t* T(Str s) { return TXT[s][g_ko ? 0 : 1]; }

// ===========================================================================
// 메뉴 정의
// ===========================================================================
enum Cmd
{
	CMD_CHECK, CMD_CLEAR, CMD_FORMAT, CMD_SEP1,
	CMD_REALTIME, CMD_ONSAVE, CMD_ONACTIVATE, CMD_SEP2,
	CMD_STRICT, CMD_HINTS, CMD_SEP3,
	CMD_ANNOT, CMD_UNDERLINE, CMD_STATUS, CMD_STATUSDETAIL, CMD_SEP4,
	CMD_FORMAT_ONSAVE, CMD_ALIGN_EQ, CMD_ALIGN_COMMENT, CMD_SEP6,
	CMD_LANG_AUTO, CMD_LANG_KO, CMD_LANG_EN, CMD_SEP5,
	CMD_SETTINGS, CMD_ABOUT,
	CMD_COUNT
};
static FuncItem    g_funcs[CMD_COUNT];
static ShortcutKey g_skCheck{ true, true, true, 'T' };   // Ctrl+Alt+Shift+T
static ShortcutKey g_skFormat{ true, true, true, 'A' };  // Ctrl+Alt+Shift+A (F 는 Notepad++ 기본 '현재 단계 펼치기'와 충돌)

// 명령 → 문자열 (언어 메뉴/구분선은 고정 텍스트)
static const wchar_t* menuText(int cmd)
{
	switch (cmd)
	{
	case CMD_CHECK:        return T(M_CHECK);
	case CMD_CLEAR:        return T(M_CLEAR);
	case CMD_FORMAT:       return T(M_FORMAT);
	case CMD_FORMAT_ONSAVE:return T(M_FORMAT_ONSAVE);
	case CMD_ALIGN_EQ:     return T(M_ALIGN_EQ);
	case CMD_ALIGN_COMMENT:return T(M_ALIGN_COMMENT);
	case CMD_REALTIME:     return T(M_REALTIME);
	case CMD_ONSAVE:       return T(M_ONSAVE);
	case CMD_ONACTIVATE:   return T(M_ONACTIVATE);
	case CMD_STRICT:       return T(M_STRICT);
	case CMD_HINTS:        return T(M_HINTS);
	case CMD_ANNOT:        return T(M_ANNOT);
	case CMD_UNDERLINE:    return T(M_UNDERLINE);
	case CMD_STATUS:       return T(M_STATUS);
	case CMD_STATUSDETAIL: return T(M_STATUSDETAIL);
	case CMD_LANG_AUTO:    return L"Language: Auto (Notepad++)";
	case CMD_LANG_KO:      return L"Language: 한국어";
	case CMD_LANG_EN:      return L"Language: English";
	case CMD_SETTINGS:     return T(M_SETTINGS);
	case CMD_ABOUT:        return T(M_ABOUT);
	default:               return L"";
	}
}

// ===========================================================================
// 유틸
// ===========================================================================
static LRESULT npp(UINT msg, WPARAM w = 0, LPARAM l = 0)
{
	return ::SendMessage(g_npp._nppHandle, msg, w, l);
}

static int currentView()
{
	int which = -1;
	npp(NPPM_GETCURRENTSCINTILLA, 0, reinterpret_cast<LPARAM>(&which));
	return which == 1 ? 1 : 0;
}

static HWND sciOf(int view) { return view == 1 ? g_npp._scintillaSecondHandle : g_npp._scintillaMainHandle; }
static HWND curSci() { return sciOf(currentView()); }

static LRESULT sci(HWND h, UINT msg, WPARAM w = 0, LPARAM l = 0) { return ::SendMessage(h, msg, w, l); }

static std::wstring toWide(std::string_view s, UINT cp = CP_UTF8)
{
	if (s.empty()) return {};
	int n = ::MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	::MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), w.data(), n);
	return w;
}

static std::string fromWide(const std::wstring& w, UINT cp)
{
	if (w.empty()) return {};
	int n = ::WideCharToMultiByte(cp, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
	std::string s(n, '\0');
	::WideCharToMultiByte(cp, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
	return s;
}

// 현재 문서 인코딩(Scintilla codepage)에 맞춰 변환
static std::string toDocEncoding(HWND h, const std::wstring& w)
{
	const int cp = (int)sci(h, SCI_GETCODEPAGE);
	return fromWide(w, cp == SC_CP_UTF8 ? CP_UTF8 : CP_ACP);
}

// ===========================================================================
// 언어 결정
//   Auto: Notepad++ 메인 메뉴 첫 항목에 한글이 있으면 한국어 (NPPN_READY 이후 정확)
//         그 전에는 Windows UI 언어로 임시 판단
// ===========================================================================
static bool containsHangul(const wchar_t* s)
{
	for (; *s; ++s)
		if (*s >= 0xAC00 && *s <= 0xD7A3) return true;
	return false;
}

static bool detectKorean()
{
	if (g_ready)
	{
		HMENU main = reinterpret_cast<HMENU>(npp(NPPM_GETMENUHANDLE, NPPMAINMENU, 0));
		wchar_t buf[128]{};
		if (main && ::GetMenuStringW(main, 0, buf, 128, MF_BYPOSITION) > 0)
			return containsHangul(buf);
	}
	return PRIMARYLANGID(::GetUserDefaultUILanguage()) == LANG_KOREAN;
}

static void resolveLanguage()
{
	switch (g_set.lang)
	{
	case Lang::Ko: g_ko = true; break;
	case Lang::En: g_ko = false; break;
	default:       g_ko = detectKorean(); break;
	}
}

// ===========================================================================
// 설정 (Plugins Config 디렉터리의 TomlLint.toml)
// ===========================================================================
static bool readFileUtf8(const std::wstring& path, std::string& out)
{
	HANDLE f = ::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (f == INVALID_HANDLE_VALUE) return false;
	LARGE_INTEGER size{};
	bool ok = ::GetFileSizeEx(f, &size) && size.QuadPart < (16 << 20);
	if (ok)
	{
		out.resize(static_cast<size_t>(size.QuadPart));
		DWORD read = 0;
		ok = out.empty() || (::ReadFile(f, out.data(), (DWORD)out.size(), &read, nullptr) && read == out.size());
	}
	::CloseHandle(f);
	return ok;
}

static bool writeFileUtf8(const std::wstring& path, const std::string& data)
{
	HANDLE f = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (f == INVALID_HANDLE_VALUE) return false;
	DWORD written = 0;
	const bool ok = ::WriteFile(f, data.data(), (DWORD)data.size(), &written, nullptr) && written == data.size();
	::CloseHandle(f);
	return ok;
}

static void saveSettings()
{
	writeFileUtf8(g_cfgPath, tomllint::configToToml(g_set, "\r\n"));
}

// v1.2 이하의 TomlLint.ini → TomlLint.toml 이전 후 TomlLint.ini.bak 으로 이름 변경
static void migrateLegacyIni(const std::wstring& dir)
{
	const std::wstring ini = dir + L"\\" + LEGACY_INI_FILE;
	if (::GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES) return;

	const wchar_t* S = L"TomlLint";
	auto rb = [&](const wchar_t* k, bool d) { return ::GetPrivateProfileIntW(S, k, d ? 1 : 0, ini.c_str()) != 0; };
	auto ri = [&](const wchar_t* k, int d) { return (int)::GetPrivateProfileIntW(S, k, d, ini.c_str()); };
	const Settings d;
	Settings c;
	c.realtime         = rb(L"RealtimeCheck", d.realtime);
	c.onSave           = rb(L"CheckOnSave", d.onSave);
	c.onActivate       = rb(L"CheckOnActivate", d.onActivate);
	c.strict10         = rb(L"StrictToml10", d.strict10);
	c.hints            = rb(L"ShowHints", d.hints);
	c.annotation       = rb(L"ShowAnnotation", d.annotation);
	c.underline        = rb(L"ShowUnderline", d.underline);
	c.statusBar        = rb(L"ShowStatusBar", d.statusBar);
	c.statusDetail     = rb(L"StatusBarDetail", d.statusDetail);
	c.formatOnSave     = rb(L"FormatOnSave", d.formatOnSave);
	c.alignEntries     = rb(L"AlignEntries", d.alignEntries);
	c.alignComments    = rb(L"AlignComments", d.alignComments);
	c.normalizeSpacing = rb(L"NormalizeSpacing", d.normalizeSpacing);
	c.trimTrailing     = rb(L"TrimTrailingSpaces", d.trimTrailing);
	c.blankLines       = rb(L"NormalizeBlankLines", d.blankLines);
	c.indentTables     = rb(L"IndentTables", d.indentTables);
	c.indentWidth      = std::clamp(ri(L"IndentWidth", d.indentWidth), 1, 8);
	c.alignMaxKeyWidth = std::clamp(ri(L"AlignMaxKeyWidth", d.alignMaxKeyWidth), 1, 200);
	c.delayMs          = std::clamp(ri(L"DelayMs", d.delayMs), 100, 10000);

	wchar_t buf[1024]{};
	::GetPrivateProfileStringW(S, L"Language", L"auto", buf, 1024, ini.c_str());
	c.lang = _wcsicmp(buf, L"ko") == 0 ? Lang::Ko : (_wcsicmp(buf, L"en") == 0 ? Lang::En : Lang::Auto);

	::GetPrivateProfileStringW(S, L"FilePatterns", L".toml;Cargo.lock;Pipfile;poetry.lock;uv.lock", buf, 1024, ini.c_str());
	c.patterns.clear();
	const std::string pats = fromWide(buf, CP_UTF8);
	size_t st = 0;
	while (st <= pats.size())
	{
		size_t en = pats.find(';', st);
		if (en == std::string::npos) en = pats.size();
		std::string tok = pats.substr(st, en - st);
		while (!tok.empty() && (tok.front() == ' ' || tok.front() == '\t')) tok.erase(tok.begin());
		while (!tok.empty() && (tok.back() == ' ' || tok.back() == '\t')) tok.pop_back();
		if (!tok.empty()) c.patterns.push_back(tok);
		st = en + 1;
	}

	g_set = c;
	if (writeFileUtf8(g_cfgPath, tomllint::configToToml(g_set, "\r\n")))
		::MoveFileExW(ini.c_str(), (ini + L".bak").c_str(), MOVEFILE_REPLACE_EXISTING);
}

// 반환: 설정 파일 문법 오류 메시지 (정상 / 파일 없음이면 빈 문자열). 오류 시 기존 설정 유지.
static std::wstring loadSettings()
{
	wchar_t dir[MAX_PATH]{};
	npp(NPPM_GETPLUGINSCONFIGDIR, MAX_PATH, reinterpret_cast<LPARAM>(dir));
	g_cfgPath = std::wstring(dir) + L"\\" + CFG_FILE;

	std::wstring err;
	std::string text;
	if (readFileUtf8(g_cfgPath, text))
	{
		std::string e;
		uint32_t line = 0;
		if (!tomllint::configFromToml(text, g_set, e, &line))
			err = std::wstring(CFG_FILE) + L" - Ln " + std::to_wstring(line) + L": " + toWide(e);
	}
	else
		migrateLegacyIni(dir);

	resolveLanguage();
	return err;
}

// ===========================================================================
// TOML 파일 판별: 언어 = TOML 이거나, 파일명이 file_patterns 에 매치
//   ".toml"      → 확장자 매치
//   "Cargo.lock" → 파일명 전체 매치 (대소문자 무시)
// ===========================================================================
static bool isTomlBuffer()
{
	int lang = -1;
	npp(NPPM_GETCURRENTLANGTYPE, 0, reinterpret_cast<LPARAM>(&lang));
	if (lang == L_TOML) return true;

	wchar_t name[MAX_PATH]{};
	npp(NPPM_GETFILENAME, MAX_PATH, reinterpret_cast<LPARAM>(name));
	const wchar_t* ext = ::PathFindExtensionW(name);

	for (const std::string& p : g_set.patterns)
	{
		const std::wstring tok = toWide(p);
		if (tok.empty()) continue;
		if (tok[0] == L'.') { if (_wcsicmp(ext, tok.c_str()) == 0) return true; }
		else if (_wcsicmp(name, tok.c_str()) == 0) return true;
	}
	return false;
}

// ===========================================================================
// 표시 (indicator / annotation / status bar)
// ===========================================================================
static bool isDark() { return npp(NPPM_ISDARKMODEENABLED) != 0; }

static void setupIndicator(HWND h)
{
	sci(h, SCI_INDICSETSTYLE, g_indicator, INDIC_SQUIGGLEPIXMAP);
	sci(h, SCI_INDICSETFORE, g_indicator, isDark() ? RGB(255, 90, 90) : RGB(230, 0, 0));
	sci(h, SCI_INDICSETUNDER, g_indicator, 0);
}

static void setupAnnotationStyle(int view)
{
	HWND h = sciOf(view);
	if (g_annotBase[view] < 0)
		g_annotBase[view] = (int)sci(h, SCI_ALLOCATEEXTENDEDSTYLES, 1);
	const int st = g_annotBase[view];
	sci(h, SCI_ANNOTATIONSETSTYLEOFFSET, st);
	// 테마/언어 변경 시 Notepad++가 스타일을 초기화하므로 매번 재설정
	const bool dark = isDark();
	sci(h, SCI_STYLESETFORE, st, dark ? RGB(255, 140, 140) : RGB(170, 0, 0));
	sci(h, SCI_STYLESETBACK, st, dark ? RGB(60, 30, 30) : RGB(255, 235, 235));
	sci(h, SCI_STYLESETITALIC, st, 1);
}

static void setStatus(const std::wstring& s)
{
	if (g_set.statusBar)
		npp(NPPM_SETSTATUSBAR, STATUSBAR_DOC_TYPE, reinterpret_cast<LPARAM>(s.c_str()));
}

static void clearMarks(HWND h)
{
	sci(h, SCI_SETINDICATORCURRENT, g_indicator);
	sci(h, SCI_INDICATORCLEARRANGE, 0, sci(h, SCI_GETLENGTH));
	sci(h, SCI_ANNOTATIONCLEARALL);
}

// ===========================================================================
// 검사
// ===========================================================================
struct LintError
{
	bool         ok = true;
	Sci_Position line = 0;   // 0-based
	Sci_Position col  = 0;   // 0-based, code point 단위
	std::wstring msg;
	Hint         hint = Hint::None;
	StrictKind   strict = StrictKind::None;
};

static std::string_view lineOf(std::string_view src, uint32_t line1)
{
	size_t st = 0;
	for (uint32_t i = 1; i < line1 && st != std::string_view::npos; ++i)
	{
		st = src.find('\n', st);
		if (st != std::string_view::npos) ++st;
	}
	if (st == std::string_view::npos || st > src.size()) return {};
	size_t en = src.find('\n', st);
	if (en == std::string_view::npos) en = src.size();
	if (en > st && src[en - 1] == '\r') --en;
	return src.substr(st, en - st);
}

static const wchar_t* strictText(StrictKind k)
{
	switch (k)
	{
	case StrictKind::InlineNewline:       return T(S_STRICT_INLINE_NL);
	case StrictKind::InlineTrailingComma: return T(S_STRICT_INLINE_COMMA);
	case StrictKind::EscapeE:             return T(S_STRICT_ESC_E);
	case StrictKind::EscapeX:             return T(S_STRICT_ESC_X);
	case StrictKind::TimeNoSeconds:       return T(S_STRICT_TIME);
	default:                              return L"";
	}
}

// 현재 문서 텍스트를 UTF-8 로 (ANSI 문서는 변환본을 buf 에 보관)
static std::string_view docUtf8(HWND h, std::string& buf)
{
	const Sci_Position len = (Sci_Position)sci(h, SCI_GETLENGTH);
	const char* p = reinterpret_cast<const char*>(sci(h, SCI_GETCHARACTERPOINTER));
	if (!p) return {};
	std::string_view src(p, (size_t)len);
	if ((int)sci(h, SCI_GETCODEPAGE) != SC_CP_UTF8)
	{
		// ANSI 문서 → UTF-8 로 변환 (TOML 표준은 UTF-8)
		buf = fromWide(toWide(src, CP_ACP), CP_UTF8);
		src = buf;
	}
	return src;
}

static LintError parseCurrent(HWND h)
{
	LintError r;
	std::string converted;
	const std::string_view src = docUtf8(h, converted);

	// 1) toml++ 파싱 (TOML 1.1)
	uint32_t pLine = UINT32_MAX, pCol = UINT32_MAX;
	toml::parse_result res = toml::parse(src);
	if (!res)
	{
		const toml::parse_error& e = res.error();
		pLine = e.source().begin.line   > 0 ? e.source().begin.line   : 1;
		pCol  = e.source().begin.column > 0 ? e.source().begin.column : 1;
		r.ok   = false;
		r.line = (Sci_Position)pLine - 1;
		r.col  = (Sci_Position)pCol - 1;
		r.msg  = toWide(e.description());
		r.hint = tomllint::findHint(e.description(), lineOf(src, pLine), pCol - 1);
	}

	// 2) TOML 1.0 엄격 모드: 1.1 전용 문법이 파싱 오류보다 앞에 있으면 그것을 보고
	if (g_set.strict10)
	{
		const tomllint::StrictIssue s = tomllint::findToml11Syntax(src);
		if (s && (s.line < pLine || (s.line == pLine && s.col < pCol)))
		{
			r.ok     = false;
			r.line   = (Sci_Position)s.line - 1;
			r.col    = (Sci_Position)s.col - 1;
			r.strict = s.kind;
			r.msg    = strictText(s.kind);
			r.hint   = Hint::None;
		}
	}
	return r;
}

static std::wstring hintText(const LintError& e)
{
	if (!g_set.hints) return {};
	if (e.strict != StrictKind::None) return T(S_STRICT_HINT);
	if (e.hint == Hint::None) return {};
	return HINT_TXT[(int)e.hint][g_ko ? 0 : 1];
}

// 오류(line, col)를 Scintilla byte position 으로 변환
static Sci_Position errorPos(HWND h, const LintError& e, Sci_Position& lineOut)
{
	const Sci_Position lines = (Sci_Position)sci(h, SCI_GETLINECOUNT);
	lineOut = e.line < lines ? e.line : lines - 1;
	const Sci_Position ls = (Sci_Position)sci(h, SCI_POSITIONFROMLINE, lineOut);
	const Sci_Position le = (Sci_Position)sci(h, SCI_GETLINEENDPOSITION, lineOut);
	Sci_Position pos = (Sci_Position)sci(h, SCI_POSITIONRELATIVE, ls, e.col);
	if (pos < ls || pos > le || (e.col > 0 && pos == 0)) pos = le;
	return pos;
}

enum class Trigger { Manual, Auto };

static void runCheck(Trigger t)
{
	HWND h = curSci();
	const int view = currentView();

	if (!isTomlBuffer())
	{
		if (t == Trigger::Auto) return;
		if (::MessageBoxW(g_npp._nppHandle, T(S_NOT_TOML), PLUGIN_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
	}

	clearMarks(h);
	const LintError e = parseCurrent(h);

	if (e.ok)
	{
		setStatus(std::wstring(L"TOML ✔ ") + T(S_OK_STATUS));
		if (t == Trigger::Manual)
			::MessageBoxW(g_npp._nppHandle, T(S_OK_BOX), PLUGIN_NAME, MB_OK | MB_ICONINFORMATION);
		return;
	}

	Sci_Position line = 0;
	const Sci_Position pos = errorPos(h, e, line);
	const Sci_Position ls = (Sci_Position)sci(h, SCI_POSITIONFROMLINE, line);
	const Sci_Position le = (Sci_Position)sci(h, SCI_GETLINEENDPOSITION, line);
	const Sci_Position col1 = (Sci_Position)sci(h, SCI_GETCOLUMN, pos) + 1;
	const std::wstring loc  = L"Ln " + std::to_wstring(line + 1) + L", Col " + std::to_wstring(col1);
	const std::wstring hint = hintText(e);

	// 1) 물결 밑줄
	if (g_set.underline)
	{
		Sci_Position s = pos, en = pos;
		if (pos < le)
		{
			en = (Sci_Position)sci(h, SCI_WORDENDPOSITION, pos, 1);
			if (en <= pos) en = (Sci_Position)sci(h, SCI_POSITIONAFTER, pos);
			if (en > le) en = le;
		}
		else if (pos > ls)
		{
			s = (Sci_Position)sci(h, SCI_POSITIONBEFORE, pos);   // 줄 끝 오류 → 직전 문자
		}
		if (en > s)
		{
			setupIndicator(h);
			sci(h, SCI_SETINDICATORCURRENT, g_indicator);
			sci(h, SCI_INDICATORFILLRANGE, s, en - s);
		}
	}

	// 2) 인라인 annotation (힌트는 둘째 줄)
	if (g_set.annotation)
	{
		setupAnnotationStyle(view);
		std::wstring txt = L" ✖ TOML: " + e.msg + L"  (Col " + std::to_wstring(col1) + L")";
		if (!hint.empty())
			txt += L"\n   ↳ " + std::wstring(T(S_HINT)) + L": " + hint;
		const std::string enc = toDocEncoding(h, txt);
		sci(h, SCI_ANNOTATIONSETTEXT, line, reinterpret_cast<LPARAM>(enc.c_str()));
		sci(h, SCI_ANNOTATIONSETSTYLE, line, 0);
		sci(h, SCI_ANNOTATIONSETVISIBLE, ANNOTATION_BOXED);
	}

	// 3) 상태바: 기본은 위치만 (칸 폭이 좁아 잘림 방지), 옵션으로 상세
	std::wstring status = L"TOML ✖ " + loc;
	if (g_set.statusDetail) status += L": " + e.msg;
	setStatus(status);

	// 4) 수동 검사: 메시지박스 + 오류 위치로 이동
	if (t == Trigger::Manual)
	{
		std::wstring box = std::wstring(T(S_ERR_BOX_TITLE)) + L"\n\n" + loc + L"\n" + e.msg;
		if (!hint.empty()) box += L"\n\n" + std::wstring(T(S_HINT)) + L": " + hint;
		::MessageBoxW(g_npp._nppHandle, box.c_str(), PLUGIN_NAME, MB_OK | MB_ICONWARNING);
		sci(h, SCI_ENSUREVISIBLEENFORCEPOLICY, line);
		sci(h, SCI_GOTOPOS, pos);
		::SetFocus(h);
	}
}

// ===========================================================================
// 포맷 ('=' 세로 정렬 등)
//   1) 원본 파싱 실패 → 포맷 안 함
//   2) 결과 재파싱 + 값 트리 동등성 검증 → 다르면 적용 안 함
//   3) 문서 전체를 단일 Undo 단위로 교체, 캐럿/스크롤 위치 복원
// ===========================================================================
static void formatCurrent(bool interactive)
{
	HWND h = curSci();
	std::string converted;
	const std::string_view src = docUtf8(h, converted);

	toml::parse_result orig = toml::parse(src);
	if (!orig)
	{
		if (interactive)
		{
			runCheck(Trigger::Auto);   // 오류 위치 표시
			::MessageBoxW(g_npp._nppHandle, T(S_FMT_SYNTAX), PLUGIN_NAME, MB_OK | MB_ICONWARNING);
		}
		return;
	}

	tomllint::FormatOptions o;
	o.alignEntries     = g_set.alignEntries;
	o.alignComments    = g_set.alignComments;
	o.normalizeSpacing = g_set.normalizeSpacing;
	o.trimTrailing     = g_set.trimTrailing;
	o.blankLines       = g_set.blankLines;
	o.indentTables     = g_set.indentTables;
	o.indentWidth      = g_set.indentWidth;
	o.alignMaxKeyWidth = g_set.alignMaxKeyWidth;
	o.commentMaxColumn = g_set.commentMaxColumn;
	o.tabWidth         = (int)sci(h, SCI_GETTABWIDTH);
	if (o.tabWidth <= 0) o.tabWidth = 4;
	switch ((int)sci(h, SCI_GETEOLMODE))
	{
	case SC_EOL_CRLF: o.eol = "\r\n"; break;
	case SC_EOL_CR:   o.eol = "\r";   break;
	default:          o.eol = "\n";   break;
	}

	// 선택 영역이 있으면 해당 줄들만 (수동 실행 시)
	if (interactive && !sci(h, SCI_GETSELECTIONEMPTY))
	{
		const Sci_Position ss = (Sci_Position)sci(h, SCI_GETSELECTIONSTART);
		const Sci_Position se = (Sci_Position)sci(h, SCI_GETSELECTIONEND);
		Sci_Position l1 = (Sci_Position)sci(h, SCI_LINEFROMPOSITION, ss);
		Sci_Position l2 = (Sci_Position)sci(h, SCI_LINEFROMPOSITION, se);
		if (l2 > l1 && se == (Sci_Position)sci(h, SCI_POSITIONFROMLINE, l2)) --l2;
		o.firstLine = (int)l1;
		o.lastLine  = (int)l2;
		o.rangeSingleGroup = true;   // 선택한 줄 전체를 한 열로 정렬
		o.blankLines = false;        // 선택 영역에서는 빈 줄 구조 유지
	}

	const std::string out = tomllint::formatToml(src, o);
	if (out == src)
	{
		setStatus(std::wstring(L"TOML ✔ ") + T(S_FMT_NOCHANGE));
		return;
	}

	toml::parse_result after = toml::parse(out);
	if (!after || !tomllint::equivalent(orig.table(), after.table()))
	{
		if (interactive)
			::MessageBoxW(g_npp._nppHandle, T(S_FMT_VERIFY), PLUGIN_NAME, MB_OK | MB_ICONERROR);
		return;
	}

	const std::string enc = ((int)sci(h, SCI_GETCODEPAGE) == SC_CP_UTF8) ? out : fromWide(toWide(out, CP_UTF8), CP_ACP);

	const Sci_Position caret     = (Sci_Position)sci(h, SCI_GETCURRENTPOS);
	const Sci_Position caretLine = (Sci_Position)sci(h, SCI_LINEFROMPOSITION, caret);
	const Sci_Position caretCol  = (Sci_Position)sci(h, SCI_GETCOLUMN, caret);
	const Sci_Position firstVis  = (Sci_Position)sci(h, SCI_GETFIRSTVISIBLELINE);

	sci(h, SCI_BEGINUNDOACTION);
	sci(h, SCI_SETTARGETRANGE, 0, sci(h, SCI_GETLENGTH));
	sci(h, SCI_REPLACETARGET, enc.size(), reinterpret_cast<LPARAM>(enc.data()));
	sci(h, SCI_ENDUNDOACTION);

	sci(h, SCI_GOTOPOS, sci(h, SCI_FINDCOLUMN, caretLine, caretCol));
	sci(h, SCI_SETFIRSTVISIBLELINE, firstVis);

	setStatus(std::wstring(L"TOML ✔ ") + T(S_FMT_DONE));
}

// ===========================================================================
// 실시간 검사 타이머 (디바운스)
// ===========================================================================
static void CALLBACK onTimer(HWND, UINT, UINT_PTR id, DWORD)
{
	::KillTimer(nullptr, id);
	if (id == g_timer) g_timer = 0;
	if (g_set.realtime) runCheck(Trigger::Auto);
}

static void scheduleCheck()
{
	if (g_timer) ::KillTimer(nullptr, g_timer);
	g_timer = ::SetTimer(nullptr, 0, (UINT)g_set.delayMs, onTimer);
}

// ===========================================================================
// 메뉴
// ===========================================================================
static void syncChecks()
{
	auto chk = [](int cmd, bool v) { npp(NPPM_SETMENUITEMCHECK, g_funcs[cmd]._cmdID, v); };
	chk(CMD_REALTIME, g_set.realtime);
	chk(CMD_ONSAVE, g_set.onSave);
	chk(CMD_ONACTIVATE, g_set.onActivate);
	chk(CMD_STRICT, g_set.strict10);
	chk(CMD_HINTS, g_set.hints);
	chk(CMD_ANNOT, g_set.annotation);
	chk(CMD_UNDERLINE, g_set.underline);
	chk(CMD_STATUS, g_set.statusBar);
	chk(CMD_STATUSDETAIL, g_set.statusDetail);
	chk(CMD_FORMAT_ONSAVE, g_set.formatOnSave);
	chk(CMD_ALIGN_EQ, g_set.alignEntries);
	chk(CMD_ALIGN_COMMENT, g_set.alignComments);
	chk(CMD_LANG_AUTO, g_set.lang == Lang::Auto);
	chk(CMD_LANG_KO, g_set.lang == Lang::Ko);
	chk(CMD_LANG_EN, g_set.lang == Lang::En);
}

// 실행 중 메뉴 텍스트 교체 (단축키 표시 "\tCtrl+..." 는 유지)
static void applyMenuLanguage()
{
	HMENU hm = reinterpret_cast<HMENU>(npp(NPPM_GETMENUHANDLE, NPPPLUGINMENU, 0));
	if (!hm) return;
	for (int i = 0; i < CMD_COUNT; ++i)
	{
		if (!g_funcs[i]._pFunc) continue;
		const UINT id = (UINT)g_funcs[i]._cmdID;
		wchar_t cur[256]{};
		if (::GetMenuStringW(hm, id, cur, 256, MF_BYCOMMAND) <= 0) continue;
		std::wstring tail;
		if (const wchar_t* tab = wcschr(cur, L'\t')) tail = tab;
		const UINT state = ::GetMenuState(hm, id, MF_BYCOMMAND);
		const std::wstring name = std::wstring(menuText(i)) + tail;
		::ModifyMenuW(hm, id, MF_BYCOMMAND | MF_STRING | ((state & MF_CHECKED) ? MF_CHECKED : MF_UNCHECKED), id, name.c_str());
	}
	::DrawMenuBar(g_npp._nppHandle);
}

static void refreshCurrent()
{
	clearMarks(curSci());
	if (isTomlBuffer()) runCheck(Trigger::Auto);
}

static void toggle(bool& v)
{
	v = !v;
	saveSettings();
	syncChecks();
	refreshCurrent();
}

static void setLanguage(Lang l)
{
	g_set.lang = l;
	saveSettings();
	const bool before = g_ko;
	resolveLanguage();
	syncChecks();
	if (before != g_ko) applyMenuLanguage();
	refreshCurrent();
}

static void cmdCheck()        { runCheck(Trigger::Manual); }
static void cmdClear()        { clearMarks(curSci()); }
static void cmdRealtime()     { toggle(g_set.realtime); }
static void cmdOnSave()       { toggle(g_set.onSave); }
static void cmdOnActivate()   { toggle(g_set.onActivate); }
static void cmdStrict()       { toggle(g_set.strict10); }
static void cmdHints()        { toggle(g_set.hints); }
static void cmdAnnot()        { toggle(g_set.annotation); }
static void cmdUnderline()    { toggle(g_set.underline); }
static void cmdStatus()       { toggle(g_set.statusBar); }
static void cmdStatusDetail() { toggle(g_set.statusDetail); }
static void cmdFormat()       { formatCurrent(true); }
static void cmdFormatOnSave() { g_set.formatOnSave = !g_set.formatOnSave; saveSettings(); syncChecks(); }
static void cmdAlignEq()      { g_set.alignEntries = !g_set.alignEntries; saveSettings(); syncChecks(); }
static void cmdAlignComment() { g_set.alignComments = !g_set.alignComments; saveSettings(); syncChecks(); }
static void cmdLangAuto()     { setLanguage(Lang::Auto); }
static void cmdLangKo()       { setLanguage(Lang::Ko); }
static void cmdLangEn()       { setLanguage(Lang::En); }

static void cmdSettings()
{
	if (::GetFileAttributesW(g_cfgPath.c_str()) == INVALID_FILE_ATTRIBUTES) saveSettings();
	npp(NPPM_DOOPEN, 0, reinterpret_cast<LPARAM>(g_cfgPath.c_str()));   // 저장 시 자동 재로딩
}

static void cmdAbout()
{
	::MessageBoxW(g_npp._nppHandle, T(S_ABOUT), PLUGIN_NAME, MB_OK | MB_ICONINFORMATION);
}

static void addItem(int i, PFUNCPLUGINCMD f, bool check = false, ShortcutKey* sk = nullptr)
{
	lstrcpynW(g_funcs[i]._itemName, menuText(i), menuItemSize);
	g_funcs[i]._pFunc = f;
	g_funcs[i]._init2Check = check;
	g_funcs[i]._pShKey = sk;
}

// ===========================================================================
// Notepad++ 플러그인 export
// ===========================================================================
BOOL APIENTRY DllMain(HINSTANCE hInst, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH) g_hInst = hInst;
	return TRUE;
}

extern "C" __declspec(dllexport) void setInfo(NppData data)
{
	g_npp = data;
	g_cfgError = loadSettings();

	addItem(CMD_CHECK,        cmdCheck, false, &g_skCheck);
	addItem(CMD_CLEAR,        cmdClear);
	addItem(CMD_FORMAT,       cmdFormat, false, &g_skFormat);
	addItem(CMD_SEP1,         nullptr);
	addItem(CMD_REALTIME,     cmdRealtime,     g_set.realtime);
	addItem(CMD_ONSAVE,       cmdOnSave,       g_set.onSave);
	addItem(CMD_ONACTIVATE,   cmdOnActivate,   g_set.onActivate);
	addItem(CMD_SEP2,         nullptr);
	addItem(CMD_STRICT,       cmdStrict,       g_set.strict10);
	addItem(CMD_HINTS,        cmdHints,        g_set.hints);
	addItem(CMD_SEP3,         nullptr);
	addItem(CMD_ANNOT,        cmdAnnot,        g_set.annotation);
	addItem(CMD_UNDERLINE,    cmdUnderline,    g_set.underline);
	addItem(CMD_STATUS,       cmdStatus,       g_set.statusBar);
	addItem(CMD_STATUSDETAIL, cmdStatusDetail, g_set.statusDetail);
	addItem(CMD_SEP4,         nullptr);
	addItem(CMD_FORMAT_ONSAVE,  cmdFormatOnSave, g_set.formatOnSave);
	addItem(CMD_ALIGN_EQ,       cmdAlignEq,      g_set.alignEntries);
	addItem(CMD_ALIGN_COMMENT,  cmdAlignComment, g_set.alignComments);
	addItem(CMD_SEP6,           nullptr);
	addItem(CMD_LANG_AUTO,    cmdLangAuto,     g_set.lang == Lang::Auto);
	addItem(CMD_LANG_KO,      cmdLangKo,       g_set.lang == Lang::Ko);
	addItem(CMD_LANG_EN,      cmdLangEn,       g_set.lang == Lang::En);
	addItem(CMD_SEP5,         nullptr);
	addItem(CMD_SETTINGS,     cmdSettings);
	addItem(CMD_ABOUT,        cmdAbout);
}

extern "C" __declspec(dllexport) const wchar_t* getName() { return PLUGIN_NAME; }

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* n)
{
	*n = CMD_COUNT;
	return g_funcs;
}

extern "C" __declspec(dllexport) void beNotified(SCNotification* n)
{
	const HWND from = reinterpret_cast<HWND>(n->nmhdr.hwndFrom);

	switch (n->nmhdr.code)
	{
	case NPPN_READY:
	{
		int id = 0;
		if (npp(NPPM_ALLOCATEINDICATOR, 1, reinterpret_cast<LPARAM>(&id)) && id > 0)
			g_indicator = id;
		setupIndicator(g_npp._scintillaMainHandle);
		setupIndicator(g_npp._scintillaSecondHandle);
		g_ready = true;

		// Auto 언어: Notepad++ 메뉴 언어로 재판정 후 다르면 메뉴 텍스트 교체
		const bool before = g_ko;
		resolveLanguage();
		if (before != g_ko) applyMenuLanguage();

		if (!g_cfgError.empty())
		{
			::MessageBoxW(g_npp._nppHandle, (std::wstring(T(S_CFG_ERROR)) + g_cfgError).c_str(), PLUGIN_NAME, MB_OK | MB_ICONWARNING);
			g_cfgError.clear();
		}

		if (g_set.onActivate && isTomlBuffer()) runCheck(Trigger::Auto);
		break;
	}

	case NPPN_SHUTDOWN:
		g_ready = false;
		if (g_timer) { ::KillTimer(nullptr, g_timer); g_timer = 0; }
		break;

	case NPPN_BUFFERACTIVATED:
	case NPPN_LANGCHANGED:
		if (g_ready && g_set.onActivate && isTomlBuffer()) runCheck(Trigger::Auto);
		break;

	case NPPN_FILEBEFORESAVE:
		// 저장 시 자동 포맷 (현재 탭만, 문법 오류 시 조용히 건너뜀)
		if (g_ready && g_set.formatOnSave && n->nmhdr.idFrom == (UINT_PTR)npp(NPPM_GETCURRENTBUFFERID) && isTomlBuffer())
			formatCurrent(false);
		break;

	case NPPN_FILESAVED:
	{
		if (!g_ready) break;
		const UINT_PTR saved = n->nmhdr.idFrom;
		// 설정 파일 저장 → 즉시 재로딩
		wchar_t path[MAX_PATH]{};
		npp(NPPM_GETFULLPATHFROMBUFFERID, saved, reinterpret_cast<LPARAM>(path));
		if (!g_cfgPath.empty() && _wcsicmp(path, g_cfgPath.c_str()) == 0)
		{
			const bool before = g_ko;
			const std::wstring err = loadSettings();
			if (!err.empty())
				::MessageBoxW(g_npp._nppHandle, (std::wstring(T(S_CFG_ERROR)) + err).c_str(), PLUGIN_NAME, MB_OK | MB_ICONWARNING);
			syncChecks();
			if (before != g_ko) applyMenuLanguage();
			break;
		}
		// "모두 저장" 시 비활성 탭은 건너뜀
		if (g_set.onSave && saved == (UINT_PTR)npp(NPPM_GETCURRENTBUFFERID) && isTomlBuffer())
			runCheck(Trigger::Auto);
		break;
	}

	case SCN_MODIFIED:
		if (g_ready && g_set.realtime
			&& (n->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
			&& from == curSci())
			scheduleCheck();
		break;

	default:
		break;
	}
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) { return TRUE; }

extern "C" __declspec(dllexport) BOOL isUnicode() { return TRUE; }
