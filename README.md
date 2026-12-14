# upkit (Universal Platform Kit)

`upkit`은 `up` 언어로 작성한 크로스플랫폼 GUI 개발 도구입니다. Windows, Linux, macOS에서 동일한 `up` 코드로 화면 트리, 상태 관리, 레이아웃, 단축키, 미디어 렌더링, PTY 세션, 자바스크립트 확장 런타임을 구성할 수 있습니다.

`up`의 어휘 범위 기반 메모리 모델에 맞춰 설계했기 때문에 가비지 컬렉터나 참조 카운팅 없이 모든 위젯 트리와 네이티브 리소스가 결정적으로 해제됩니다.

## 핵심 구성 요소

`upkit`은 다섯 계층으로 나뉘어 있으며 각 계층은 독립적으로 테스트하고 조합할 수 있습니다.

- **코어 엔진 (`src/core/`)**: 가상 UI 트리(`UiNode`), 구조적 변경분 계산(`uiDiffTrees`), 배치 업데이트와 실행 취소 스택을 포함한 반응형 상태 저장소(`StateStore`, `HistoryStack`), Flexbox/Grid/재귀 분할창 레이아웃(`layout.up`), 플랫폼별 `Mod` 키 정규화를 지원하는 단축키 레지스트리(`ShortcutRegistry`), 라우터, 포커스 트랩, 다국어 카탈로그, 애니메이션 보간 함수를 제공합니다.
- **디자인 시스템 (`src/theme/`)**: 그림자를 배제하고 무채색 계조와 여백으로 위계를 표현하는 평면 디자인 토큰(`ThemeSpec`, `ThemeRegistry`)을 기본 탑재합니다. `Sungmin Dark`, `Sungmin Light`, `Up Minimal Dark`, `Up Minimal Light`, `Monochrome Ink`, `Nord Slate` 6종의 기본 테마와 사용자 JSON 테마 로딩, 그리고 그림자나 이모지 혼입을 검사하는 정적 감사기(`designAuditCss`)를 제공합니다.
- **위젯 라이브러리 (`src/widgets/`)**: 레이아웃 프리미티브, 입력 컨트롤과 폼 검증기, 탭 바, 재귀 분할 뷰, 모달, 드로어, 퍼지 검색 커맨드 팔레트, 테이블, 인라인 이미지 확대 라이트박스, 오디오 플레이어, 비디오 플레이어, SVG 기반 `Canvas2D`까지 실무 데스크톱 앱에 필요한 40종 이상의 위젯을 포함합니다.
- **크로스플랫폼 네이티브 호스트 (`native/`, `src/platform/`)**: 외부 개발 헤더 없이 `zig cc`로 빌드되는 `upkit_native.c`를 `up`의 `dynlib`으로 연결합니다. Linux에서는 GTK3/WebKit2GTK와 `forkpty`, `libjavascriptcoregtk` 기반 FTL JIT 자바스크립트 엔진을 동적으로 불러오며, macOS에서는 AppKit/WKWebView와 JavaScriptCore, Windows에서는 Win32와 `CreatePseudoConsole` ConPTY를 사용합니다.
- **헤드리스 테스트 드라이버 (`src/platform/headless.up`)**: 디스플레이 서버 없이도 화면 마운트, 클릭, 입력, 단축키, 클립보드 미디어 붙여넣기, ARIA 역할 조회, 변경 패치 수 검증, 디자인 규칙 감사를 결정적으로 수행할 수 있습니다.

## 빠른 시작

먼저 네이티브 브리지 라이브러리를 빌드한 뒤 테스트와 예제 앱을 실행합니다.

```bash
./native/build_native.sh
up test --coverage tests/
up lint src/ tests/ examples/
up run examples/showcase_app.up
```

다른 `up` 프로젝트에서 `upkit`을 가져다 쓰려면 `upkg.toml`의 `[dependencies]` 항목에 경로를 등록합니다.

```toml
[dependencies]
upkit = "../upkit"
```

등록을 마치면 소스 파일에서 `import UiNode from upkit.core.node` 형태로 바로 모듈을 불러올 수 있습니다.

## 문서 안내

세부 동작 원리와 전체 API 명세는 아래 문서에서 주제별로 확인할 수 있습니다.

| 문서 | 다루는 내용 |
| --- | --- |
| [개발자 가이드](./docs/GUIDE.md) | 아키텍처 개요, 화면 트리 구성, 상태 관리, 레이아웃, 크로스플랫폼 빌드와 테스트 흐름 |
| [API 레퍼런스](./docs/REFERENCE.md) | `core`, `theme`, `widgets`, `platform`, `native` 모듈의 전체 클래스와 함수 명세 |
| [레이아웃과 위젯 가이드](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, 재귀 `SplitNode`, 가상 스크롤, 폼 검증, 커맨드 팔레트 활용법 |
| [테마와 미디어 가이드](./docs/guides/theming_and_media.md) | 라이트/다크 토큰, 사용자 JSON 테마, 클립보드 이미지/오디오/비디오 및 라이트박스 구성 |
| [네이티브 호스트와 테스트 가이드](./docs/guides/native_and_testing.md) | `NativeHost`, PTY 세션, `FastJsRuntime`, `HeadlessDriver` 기반 E2E 검증 절차 |

## 라이선스

`upkit`은 Apache License 2.0으로 배포됩니다.
