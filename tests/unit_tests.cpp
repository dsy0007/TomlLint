// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 dsy0007
//
// TomlLint unit tests (StrictCheck.h / Hints.h)
// build.bat x64 test  로 실행 (또는: g++ -std=c++17 -Ivendor/tomlplusplus -Isrc tests/unit_tests.cpp)
#define TOML_EXCEPTIONS 0
#define TOML_ENABLE_FORMATTERS 0
#include "toml.hpp"
#include "StrictCheck.h"
#include "Hints.h"
#include "Formatter.h"
#include "Equivalent.h"
#include "SettingsToml.h"
#include <iostream>
using namespace tomllint;
int fails=0;
void S(const char* src, StrictKind k, int line=0,int col=0){ auto r=findToml11Syntax(src); bool ok=r.kind==k && (!line || (r.line==(uint32_t)line && r.col==(uint32_t)col));
 if(!ok){fails++; std::cout<<"STRICT FAIL ["<<src<<"] got "<<(int)r.kind<<" L"<<r.line<<" C"<<r.col<<"\n";}}
void H(const char* src, Hint h){ auto r=toml::parse(std::string_view(src)); if(r){std::cout<<"PARSED OK?? "<<src<<"\n";fails++;return;}
 auto&e=r.error(); std::string_view s(src); size_t ln=e.source().begin.line, st=0; for(size_t i=1;i<ln;i++) st=s.find('\n',st)+1; size_t en=s.find('\n',st); if(en==std::string_view::npos) en=s.size();
 auto got=findHint(e.description(), s.substr(st,en-st), e.source().begin.column-1); if(got!=h){fails++; std::cout<<"HINT FAIL ["<<src<<"] got "<<(int)got<<" msg="<<e.description()<<"\n";}}

// 포맷 결과 비교 + 의미 동등성 + 멱등성(두 번 포맷해도 동일) 검사
void F(const char* src, const char* expect, tomllint::FormatOptions o = {}){
 std::string out=formatToml(src,o);
 if(out!=expect){fails++; std::cout<<"FORMAT FAIL\n--- input\n"<<src<<"--- expected\n"<<expect<<"--- got\n"<<out<<"---\n"; return;}
 if(formatToml(out,o)!=out){fails++; std::cout<<"NOT IDEMPOTENT ["<<src<<"]\n";}
 auto a=toml::parse(std::string_view(src)), b=toml::parse(std::string_view(out));
 if(!a||!b||!equivalent(a.table(),b.table())){fails++; std::cout<<"NOT EQUIVALENT ["<<src<<"]\n";}}
int main(){ std::cout << "TomlLint unit tests\n";
 using K=StrictKind;
 S("a = 1\n", K::None);
 S("o = { a = 1, b = 2 }\n", K::None);
 S("o = {\n a = 1 }\n", K::InlineNewline,1,6);
 S("o = { a = 1, }\n", K::InlineTrailingComma,1,12);
 S("o = { a = [\n 1,\n 2,\n ] }\n", K::None);
 S("o = { a = [1,], b = 2 }\n", K::None);
 S("o = { a = { b = 1 }, }\n", K::InlineTrailingComma);
 S("s = \"\\e[0m\"\n", K::EscapeE,1,6);
 S("s = \"\\x41\"\n", K::EscapeX);
 S("s = '\\e'\n", K::None);
 S("s = '''\\x'''\n", K::None);
 S("s = \"\"\"\nab\\e\"\"\"\n", K::EscapeE,2,3);
 S("s = \"{\"\nt = 1\n", K::None);
 S("# { \nt = 1\n", K::None);
 S("t = 07:32:00\n", K::None);
 S("t = 07:32\n", K::TimeNoSeconds,1,5);
 S("t = 1979-05-27T07:32Z\n", K::TimeNoSeconds,1,16);
 S("t = 1979-05-27 07:32\n", K::TimeNoSeconds,1,16);
 S("t = 1979-05-27T07:32:00+09:00\n", K::None);
 S("t = 1979-05-27 07:32:00.999-07:00\n", K::None);
 S("[a.\"b]c\"]\nx = { y = 1 }\n", K::None);
 S("[[arr]]\nx = [ { a = 1 },\n { a = 2 } ]\n", K::None);
 S("a = \"한글\" \no = { k = 1,\n}\n", K::InlineNewline,2,13);
 S("f = 1e+5\ni = -3\nh = 0xFF\n", K::None);
 S("s = \"\"\"a\"\"\"\"\no = {a=1,}\n", K::InlineTrailingComma,2,9);
 S("o = {a=1}\r\nb = {\r\n}\r\n", K::InlineNewline,2,6);
 using H_=Hint;
 H("debug = True\n", H_::BoolCase);
 H("a = FALSE\n", H_::BoolCase);
 H("a = null\n", H_::NoNull);
 H("a = None\n", H_::NoNull);
 H("a = yes\n", H_::YesNo);
 H("a = hello\n", H_::Unquoted);
 H("a = [True]\n", H_::BoolCase);
 H("a = \"abc\n", H_::UnclosedString);
 H("a = 'abc\n", H_::UnclosedString);
 H("a = \"\"\"abc\n", H_::UnclosedString);
 H("a = 1\na = 2\n", H_::Duplicate);
 H("[a]\n[a]\n", H_::Duplicate);
 H("a: 1\n", H_::Colon);
 H("on: 1\n", H_::Colon);
 H("a b = 1\n", H_::KeySpace);
 H("a = 1 b = 2\n", H_::OnePerLine);
 H("a = \n", H_::MissingValue);
 H("a = 01\n", H_::LeadingZero);
 H("p = \"C:\\Users\\dsy\"\n", H_::Escape);
 H("a = [1, 2\nb = 3\n", H_::ArrayClose);
 H("a = {x=1\n", H_::InlineClose);
 H("[table\n", H_::HeaderClose);
 H("d = 2024-02-30\n", H_::InvalidDate);
 tomllint::FormatOptions noAlign; noAlign.alignEntries=false; noAlign.alignComments=false;
 tomllint::FormatOptions indent; indent.indentTables=true;
 tomllint::FormatOptions range; range.firstLine=3; range.lastLine=4;
 tomllint::FormatOptions sel; sel.firstLine=0; sel.lastLine=7; sel.rangeSingleGroup=true; sel.blankLines=false;
 tomllint::FormatOptions crlf; crlf.eol="\r\n";
 F("a=1\nbbb = 2\n", "a   = 1\nbbb = 2\n");
 F("a=1\n\nbbb=2\n", "a = 1\n\nbbb = 2\n");
 F("a=1 # x\nbbb=22   # y\n", "a   = 1   # x\nbbb = 22  # y\n");
 F("a=1 # x\nbbb=22   # y\n", "a = 1  # x\nbbb = 22  # y\n", noAlign);
 F("ports = [ 80,   443, 8080 ]\n", "ports = [80, 443, 8080]\n");
 F("o={x=1,y=[1,2],z={w=\"a\"}}\n", "o = { x = 1, y = [1, 2], z = { w = \"a\" } }\n");
 F("e=[]\nt={}\n", "e = []\nt = {}\n");
 F("dt=1979-05-27 07:32:00Z\nx = 1\n", "dt = 1979-05-27 07:32:00Z\nx  = 1\n");
 F("url=\"http://x/#f\" # c\n\"a=b\"='x=y'\n", "url   = \"http://x/#f\"  # c\n\"a=b\" = 'x=y'\n");
 F("a . b=1\n[ s . t ]\nc=1\n", "a.b = 1\n\n[s.t]\nc = 1\n");
 F("[[ arr ]]\nx=1\n[[arr]]\nx=2\n", "[[arr]]\nx = 1\n\n[[arr]]\nx = 2\n");
 F("\n\na=1\n\n\n\nb=2\n\n\n", "a = 1\n\nb = 2\n");
 F("a=1\n# about t\n[t]\nb=2\n", "a = 1\n\n# about t\n[t]\nb = 2\n");
 F("s = \"\"\"\nkeep   \n  this  \"\"\"\nlonger_key = 1\n", "s          = \"\"\"\nkeep   \n  this  \"\"\"\nlonger_key = 1\n");
 F("arr = [\n    1,   2,   \n    3,  # c\n]\nx=1\n", "arr = [\n    1,   2,\n    3,  # c\n]\nx   = 1\n");
 F("\"한글키\" = 1\nabcdefgh = 2\n", "\"한글키\" = 1\nabcdefgh = 2\n");
 F("\"한\" = 1\nabcdefgh = 2\n", "\"한\"     = 1\nabcdefgh = 2\n");
 F("[t]\na=1\n[t.u]\nbb=2\n", "[t]\na = 1\n\n  [t.u]\n  bb = 2\n", indent);
 F("a=1\nbb=2\n\nc=1\nddd=2\neeee=3\n", "a=1\nbb=2\n\nc   = 1\nddd = 2\neeee=3\n", range);
 F("title=1\nversion=2\n\n[server]\nhost=3\n\n[[p]]\nenabled=4\nafter=5\n",
   "title   = 1\nversion = 2\n\n[server]\nhost    = 3\n\n[[p]]\nenabled = 4\nafter=5\n", sel);
 F("a=1\r\nbb=2\r\n", "a  = 1\r\nbb = 2\r\n", crlf);
 F("a=1\nbb=2", "a  = 1\nbb = 2");
 F("very_long_key_name_exceeding_the_alignment_limit_of_forty = 1\nb = 2\ncc = 3\n",
   "very_long_key_name_exceeding_the_alignment_limit_of_forty = 1\nb  = 2\ncc = 3\n");
 F("[x] # hc\n\ttab=1\n\tk2 = 2\n", "[x]  # hc\n\ttab = 1\n\tk2  = 2\n");
 F("lit='C:\\path\\'\nn = nan\n", "lit = 'C:\\path\\'\nn   = nan\n");
 // ---- 설정 파일 (TomlLint.toml) ----
 { tomllint::Config c; c.lang=tomllint::Lang::Ko; c.delayMs=777; c.strict10=false; c.patterns={".toml","Cargo.lock","a\"b\\c"};
   const std::string txt=tomllint::configToToml(c); tomllint::Config r; std::string e;
   if(!tomllint::configFromToml(txt,r,e) || r.lang!=tomllint::Lang::Ko || r.delayMs!=777 || r.strict10 || r.patterns!=c.patterns){fails++; std::cout<<"CONFIG ROUNDTRIP FAIL "<<e<<"\n";}
   if(tomllint::formatToml(txt,{})!=txt){fails++; std::cout<<"CONFIG NOT FORMATTED\n";}
   if(findToml11Syntax(txt)){fails++; std::cout<<"CONFIG NOT TOML 1.0\n";} }
 { tomllint::Config r; std::string e; // 범위 밖 값은 clamp, 타입 불일치는 기본값
   if(!tomllint::configFromToml("[check]\ndelay_ms = 5\nrealtime = \"x\"\n[format]\nindent_width = 99\n",r,e) || r.delayMs!=100 || !r.realtime || r.indentWidth!=8){fails++; std::cout<<"CONFIG CLAMP FAIL\n";} }
 { tomllint::Config r; r.delayMs=1234; std::string e; uint32_t ln=0; // 문법 오류: 기존 값 유지
   if(tomllint::configFromToml("[check\n",r,e,&ln) || r.delayMs!=1234 || ln!=1){fails++; std::cout<<"CONFIG ERROR FAIL\n";} }
 std::cout<<(fails?"FAILURES: ":"ALL PASS ")<<fails<<"\n"; return fails ? 1 : 0;}
