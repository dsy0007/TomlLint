# TOML Lint for Notepad++

[English](README.md) | **한국어**

Notepad++용 오프라인 TOML 문법 검사 · 정렬 플러그인입니다.
입력하는 동안 오류를 표시하고 해결 힌트를 보여주며, 주석·키 순서·값을 건드리지 않고 `=`를 세로로 정렬합니다.

- 인터넷 연결, 런타임, 외부 도구 불필요 — 네이티브 DLL 하나
- 파서: [toml++](https://github.com/marzer/tomlplusplus) v3.5.1 (TOML v1.1.0) 내장
- 한국어 / 영어 UI
- Notepad++ 8.7 이상 필요 (x64, x86, ARM64)

---

## 기능

| | |
|---|---|
| **실시간 검사** | 입력 중(지연 후), 저장 시, 파일 열기·탭 전환 시, 수동 실행 |
| **오류 표시** | 오류 위치 물결 밑줄, 오류 줄 아래 메시지 박스, 상태바 요약 |
| **해결 힌트** | 흔한 실수 16종 안내 — `True` → `true`, `null`, 따옴표 없는 문자열, Windows 경로의 `\` 등 |
| **TOML 1.0 엄격 모드** | TOML 1.1 전용 문법을 오류로 표시해 TOML 1.0 파서와의 호환 유지 |
| **포맷터** | `=`·줄 끝 주석 세로 정렬, 공백 정리 — 모든 값이 그대로인지 검증 후 적용 |
| **TOML 설정 파일** | `TomlLint.toml`, 저장하면 즉시 반영 |

## 설치

### 플러그인 관리

`플러그인` › `플러그인 관리…` › `사용 가능` › **TOML Lint** 검색 › `설치`
<!-- nppPluginList 등록 후 사용 가능 -->

### 수동 설치

1. [Releases](https://github.com/dsy0007/TomlLint/releases)에서 `TomlLint-<버전>-x64.zip` (또는 `-x86`, `-arm64`) 다운로드
2. Notepad++ 종료
3. `TomlLint.dll`을 `<Notepad++ 폴더>\plugins\TomlLint\TomlLint.dll` 위치에 압축 해제
   폴더명은 반드시 `TomlLint`, DLL 비트수는 Notepad++와 같아야 함 (`?` › `Notepad++ 정보`)
4. Notepad++ 실행 → `플러그인` › `TOML Lint` 메뉴 확인

## 사용법

### 명령

| 명령 | 단축키 |
|---|---|
| TOML 문법 검사 실행 | `Ctrl+Alt+Shift+T` |
| TOML 포맷 (`=` 정렬) | `Ctrl+Alt+Shift+A` |
| 오류 표시 지우기 | |

단축키는 `설정` › `단축키 관리…` › `Plugin commands`에서 변경할 수 있습니다.

나머지 메뉴는 모두 켜기/끄기 옵션입니다: 검사 시점, 엄격 모드, 힌트, 오류 표시 방식, 저장 시 자동 포맷, `=`·주석 정렬, UI 언어(Auto / 한국어 / English).
**Auto**는 Notepad++ UI 언어를 따릅니다.

### 검사 대상 파일

언어가 **TOML**인 파일, 또는 파일명이 `file_patterns`에 맞는 파일
(기본값: `*.toml`, `Cargo.lock`, `Pipfile`, `poetry.lock`, `uv.lock`).
수동 검사는 모든 파일에서 실행할 수 있습니다.

## 포맷터

```toml
# 적용 전
[server]
host="127.0.0.1"
ports = [ 80,   443, 8080 ]  # ports
max_connections = 1000 # limit
```

```toml
# 적용 후
[server]
host            = "127.0.0.1"
ports           = [80, 443, 8080]  # ports
max_connections = 1000             # limit
```

**변경하는 것**

- 블록(빈 줄 또는 테이블 헤더로 구분) 단위 `=` 세로 정렬
- 블록 단위 줄 끝 주석 세로 정렬
- 공백 정리: `key = value`, `[1, 2]`, `{ a = 1 }`, `[a.b]`
- 줄 끝 공백 제거, 연속 빈 줄 1줄로, 테이블 앞 빈 줄 1줄
- (옵션) `[a.b]` 같은 하위 테이블 들여쓰기

**변경하지 않는 것**

- 주석, 키 순서, 따옴표 종류, 숫자 표기
- 여러 줄 문자열·여러 줄 배열·여러 줄 인라인 테이블의 내용

**선택 영역** — 드래그한 영역이 있으면 선택한 줄만 포맷하며, 빈 줄·테이블 헤더와 관계없이 **한 열로** 정렬합니다. 빈 줄은 그대로 둡니다.

**안전장치**

1. 문법 오류가 있는 파일은 포맷하지 않습니다.
2. 결과를 다시 파싱해 원본과 값을 하나하나 비교하고, 다르면 적용하지 않습니다.
3. 전체 변경이 Undo 한 번(`Ctrl+Z`)으로 되돌려집니다.

## TOML 1.0 엄격 모드

기본값 켜짐. toml++는 TOML 1.1을 허용하므로, 아래 TOML 1.1 전용 문법을 오류로 표시합니다.

| 문법 | 예 |
|---|---|
| 인라인 테이블 안 줄바꿈 | `a = {`⏎`x = 1 }` |
| 인라인 테이블 마지막 쉼표 | `a = { x = 1, }` |
| `\e`, `\xHH` 이스케이프 | `"\e[0m"`, `"\x41"` |
| 초를 생략한 시간 | `07:32`, `1979-05-27T07:32Z` |

사용하는 도구가 모두 TOML 1.1을 지원하면 끄면 됩니다.

## 해결 힌트

| 실수 | 힌트 |
|---|---|
| `True`, `FALSE` | 불리언은 소문자만: `true` / `false` |
| `null`, `None`, `nil` | TOML에는 null이 없음 — 키 삭제 또는 기본값 사용 |
| `yes`, `no`, `on`, `off` | 불리언이 아님 — `true` / `false` 사용 |
| `name = hello` | 문자열은 따옴표로 감싸기 |
| `"abc` | 닫히지 않은 문자열 |
| 같은 키·테이블 두 번 정의 | 중복 정의 불가 |
| `key: value` | `:` 대신 `=` |
| `my key = 1` | 공백 있는 키는 따옴표: `"my key" = 1` |
| `a = 1 b = 2` | 한 줄에 키-값 하나 |
| `a =` | 값 누락 |
| `01` | 앞자리 0 불가 (8진수는 `0o17`) |
| `"C:\Users"` | `\`는 이스케이프 — `'C:\Users'` 또는 `\\` 사용 |
| `]` / `}` 누락 | 배열·인라인 테이블·테이블 헤더의 괄호 또는 쉼표 누락 |
| `2024-02-30` | 존재하지 않는 날짜/시간 |

## 설정

옵션은 Notepad++ 플러그인 설정 폴더의 **`TomlLint.toml`**에 저장됩니다
(설치판: `%AppData%\Notepad++\plugins\config\`, 포터블: `<Notepad++ 폴더>\plugins\Config\`).
`플러그인` › `TOML Lint` › `설정 파일 열기 (TomlLint.toml)`로 열고, 저장하면 즉시 반영됩니다.

```toml
[check]
realtime      = true  # check while typing
delay_ms      = 500   # real-time check delay (100-10000)
on_save       = true  # check when a file is saved
on_activate   = true  # check on file open / tab switch
strict_toml10 = true  # reject TOML 1.1-only syntax
# files to check: ".ext" = extension, otherwise full file name
file_patterns = [".toml", "Cargo.lock", "Pipfile", "poetry.lock", "uv.lock"]

[display]
language          = "auto"  # "auto" | "ko" | "en"
hints             = true    # show fix hints
annotation        = true    # inline error box below the line
underline         = true    # squiggly underline at the error
status_bar        = true    # result in the status bar
status_bar_detail = false   # include the full message

[format]
on_save               = false  # format before saving
align_entries         = true   # align '='
align_comments        = true   # align trailing comments
normalize_spacing     = true   # key = value, [1, 2], { a = 1 }
trim_trailing_spaces  = true
normalize_blank_lines = true   # one blank line max, one before tables
indent_tables         = false  # indent sub-tables like [a.b]
indent_width          = 2
align_max_key_width   = 40     # longer keys are not aligned
comment_max_column    = 80     # longer lines are not comment-aligned
```

- 설정 파일에 문법 오류가 있으면 이전 설정을 유지하고 오류를 알려줍니다.
- 메뉴에서 옵션을 바꾸면 파일을 다시 쓰므로 직접 추가한 주석은 남지 않습니다.
- v1.2 이하의 `TomlLint.ini` 설정은 자동으로 옮겨지고, 기존 파일은 `TomlLint.ini.bak`으로 이름이 바뀝니다.

## 소스에서 빌드

필요: Visual Studio 2022 이상 + **C++를 사용한 데스크톱 개발** 워크로드. 그 외 의존성은 모두 `vendor/`에 포함되어 있습니다.

```bat
build.bat x64          :: build\x64\Release\TomlLint.dll
build.bat Win32        :: 32비트
build.bat ARM64        :: ARM64
build.bat x64 test     :: 빌드 + 단위 테스트
install.bat x64        :: Notepad++에 복사 (관리자 권한 요청)
```

`build.bat`은 `vswhere`로 Visual Studio를 찾으므로 일반 명령 프롬프트에서 실행할 수 있습니다. `CMakeLists.txt`도 제공합니다.

### 릴리스

```bat
package.bat x64 Win32 ARM64   :: dist\TomlLint-<버전>-<arch>.zip, SHA256SUMS.txt, nppPluginList 항목
```

버전은 `src/version.h` 한 곳에서만 관리합니다. `v<버전>` 태그를 push하면 GitHub Actions가 모든 아키텍처를 빌드하고 zip·해시·nppPluginList 항목이 포함된 Release를 만듭니다.

### 구조

```
src/TomlLint.cpp     플러그인 진입점, 검사, 표시, 메뉴, UI 문자열
src/StrictCheck.h    TOML 1.1 전용 문법 스캐너 (엄격 모드)
src/Hints.h          해결 힌트 판별
src/Formatter.h      텍스트 기반 포맷터
src/Equivalent.h     포맷 검증용 값 트리 비교
src/SettingsToml.h   TomlLint.toml 읽기/쓰기
src/version.h        플러그인 버전 (단일 관리)
tests/               단위 테스트, 샘플 파일
.github/workflows/   CI 빌드·테스트·릴리스
vendor/              Notepad++ 플러그인 헤더, toml++
```

## 제약

- 파일당 첫 번째 오류 하나만 표시합니다 (파서가 첫 오류에서 멈춤).
- 파서 오류 원문은 영어입니다. 힌트·메뉴·안내창은 UI 언어를 따릅니다.
- 엄격 모드는 위에 나열한 TOML 1.1 변경점 4가지만 탐지합니다.
- 오류 표시에 Scintilla annotation을 사용하므로, 같은 문서에 annotation을 쓰는 다른 플러그인과 서로 지울 수 있습니다.
- 상태바 결과는 "문서 형식" 칸에 표시되며 탭을 바꾸면 Notepad++가 원래 값으로 되돌립니다.

## 변경 이력

[CHANGELOG.md](CHANGELOG.md) 참고.

## 라이선스

TOML Lint는 GNU General Public License v2.0 이상(GPL-2.0-or-later)으로 배포됩니다 — [LICENSE](LICENSE) 참고.

사용한 외부 구성요소:

- [toml++](https://github.com/marzer/tomlplusplus) (Mark Gillard) — MIT License
- [Notepad++ plugin template](https://github.com/npp-plugins/plugintemplate) 헤더 — GPL-2.0
