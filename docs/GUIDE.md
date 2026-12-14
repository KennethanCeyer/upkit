# upkit 개발자 가이드

이 가이드는 `upkit`을 사용해 크로스플랫폼 GUI 애플리케이션을 설계하고 구현하는 전체 흐름을 설명합니다. 화면 트리를 조립하는 기초 단계부터 반응형 상태 관리, 분할창 레이아웃, 클립보드 미디어 처리, 네이티브 호스트 연동, 자동화 테스트까지 순서대로 다룹니다.

## 1. 아키텍처 개요

`upkit`은 애플리케이션 로직을 순수 `up` 코드로 유지하면서 운영체제 의존 부분만 얇은 네이티브 브리지(`native/upkit_native.c`)로 분리합니다. 이 구조 덕분에 UI 상태, 레이아웃 계산, 테마 검증, 단축키 해석 같은 핵심 동작이 Windows, Linux, macOS에서 동일하게 실행됩니다.

전체 데이터 흐름은 네 단계로 순환합니다.

1. 사용자 입력이나 시스템 이벤트가 `UiEvent`로 수집됩니다.
2. 단축키 레지스트리와 애플리케이션 핸들러가 `StateStore` 상태를 갱신합니다.
3. 갱신된 상태를 바탕으로 선언형 위젯 함수가 새로운 `UiNode` 트리를 생성합니다.
4. `uiDiffTrees`가 이전 트리와의 차이를 계산하고, 렌더러가 변경된 화면을 네이티브 WebView 창 또는 헤드리스 드라이버에 반영합니다.

이 단방향 흐름은 상태를 예측 가능하게 유지하며, 화면 렌더링 없이도 모든 사용자 상호작용을 헤드리스 환경에서 그대로 검증할 수 있는 기반이 됩니다.

## 2. 화면 트리와 위젯 조합

`upkit`의 모든 화면 요소는 `UiNode` 인스턴스로 표현됩니다. 노드는 고유 식별자 `id`, 종류 `kind`, 문자열 본문 `text`, 속성 맵 `props`, 인라인 스타일 `styles`, 접근성 속성 `aria`, 이벤트 맵 `events`, 그리고 자식 목록 `children`을 가집니다.

직접 `UiNode`를 조립하는 대신 `src/widgets/widgets.up`에 준비된 위젯 빌더를 조합하면 일관된 접근성 속성과 디자인 토큰이 자동으로 적용됩니다.

```up
import uiColumn, uiRow, uiHeading, uiText, uiButton, uiSpacer from upkit.widgets.widgets

func buildHeader(title: str) -> UiNode {
    bar = uiRow("header", 8)
    bar.addChild(uiHeading("header-title", 2, title))
    bar.addChild(uiSpacer("header-spacer"))
    bar.addChild(uiButton("header-new", "새 탭", "primary", "tab:new"))
    return bar
}
```

아이콘 위젯 `uiIcon`은 Remix Icons(`ri-*`)만 허용합니다. 잘못된 이름이나 이모지가 들어오면 기본 아이콘으로 안전하게 대체되므로 화면 전체의 시각 규칙이 무너지지 않습니다. 위젯을 조합해 만든 트리는 이후 상태 변경 시 구조적 비교 대상이 됩니다.

## 3. 반응형 상태 관리와 실행 취소

애플리케이션 상태는 `StateStore`에 키-값 형태로 보관합니다. 문자열, 정수, 불리언 읽기 메서드를 제공하며, 동일한 값으로 다시 저장할 때는 리비전을 올리지 않아 불필요한 재렌더링을 막습니다.

여러 필드를 한 번에 바꿀 때는 `beginBatch`와 `commitBatch`로 묶습니다. 배치가 끝나는 시점에 변경된 키의 구독자와 와일드카드(`*`) 구독자 목록이 중복 없이 반환됩니다.

```up
import StateStore, HistoryStack from upkit.core.reactive

store = StateStore()
store.subscribe("theme", "renderer")
store.beginBatch()
store.set("theme", "sungmin-light")
store.setInt("fontSize", 14)
targets = store.commitBatch()
```

설정 변경이나 문서 편집처럼 이전 상태로 되돌릴 수 있어야 하는 영역에는 `HistoryStack`을 함께 둡니다. 최대 보관 개수를 지정해 메모리 사용량을 제한하며, 실행 취소 뒤 새 상태를 밀어 넣으면 기존 분기 이력이 자동으로 정리됩니다.

## 4. 레이아웃 엔진과 분할 뷰

화면 배치는 `src/core/layout.up`의 순수 `up` 레이아웃 엔진이 계산합니다. 컨테이너 영역 `Rect`와 항목 목록을 넘기면 각 항목의 최종 좌표와 크기가 담긴 `ComputedBox` 목록이 반환됩니다.

- `layoutComputeFlex`: 행(`FlexDirection.Row`)과 열(`FlexDirection.Column`) 방향 배치, `grow` 비율 분배, 최소/최대 크기 제한, 주축과 교차축 정렬을 계산합니다.
- `layoutComputeGrid`: 고정 열 수와 행 높이, 열/행 간격에 맞춰 격자 좌표를 산출합니다.
- `layoutComputeSplit`: `SplitNode` 이진 트리를 재귀적으로 순회해 수평 및 수직 분할창 영역을 계산하며, 최소 폭 `minPanePx` 이하로 패널이 찌그러지지 않도록 보정합니다.
- `layoutVirtualWindow`: 수만 줄에 달하는 로그나 터미널 스크롤백을 표시할 때 현재 스크롤 위치와 `overscan`을 기준으로 화면에 그려야 할 인덱스 구간만 계산합니다.

계산된 `ComputedBox` 목록은 그대로 `layoutHitTest`에 전달해 마우스 좌표가 어느 패널 위에 있는지 판별하는 데 활용할 수 있습니다.

## 5. 크로스플랫폼 단축키와 입력 처리

운영체제마다 주 제어 키가 다릅니다. macOS는 Command(`Meta`), Windows와 Linux는 Control(`Ctrl`)을 기본으로 사용합니다. `ShortcutRegistry`는 단축키 등록 시 `Mod` 접두사를 현재 플랫폼에 맞게 자동 변환합니다.

```up
import ShortcutRegistry, makeKeyEvent from upkit.core.events

keys = ShortcutRegistry("macos")
keys.register("Mod+D", "pane:splitRight", "오른쪽 분할", "terminal")
keys.register("Mod+K", "palette:open", "명령 팔레트", "global")
```

이벤트가 들어오면 현재 활성 스코프를 먼저 조회하고, 일치하는 항목이 없으면 `global` 스코프를 조회합니다. 메뉴나 커맨드 팔레트에 단축키를 표시할 때는 `displayChord`를 호출해 플랫폼 표기(`Cmd+D` 또는 `Ctrl+D`)로 출력할 수 있습니다.

## 6. 디자인 시스템과 라이트/다크 테마

`upkit`의 기본 테마는 그림자를 쓰지 않고 표면 명도 단계(`bgCanvas`, `bgSubtle`, `bgElevated`, `bgActive`)와 4px 간격 리듬으로 계층을 표현합니다. 영문과 숫자는 `Gilroy`, 한글은 `Pretendard`, 코드와 터미널 출력은 `Roboto Mono`를 사용하도록 CSS 변수에 정의합니다.

`ThemeRegistry`에는 6종의 기본 테마가 등록되어 있으며, 외부 JSON 파일에서 사용자 테마를 불러올 수 있습니다. 작성한 스타일시트나 화면 문자열에 금지된 그림자 속성이나 이모지가 들어갔는지 확인하려면 `designAuditCss`를 실행합니다.

## 7. 네이티브 호스트, PTY, 자바스크립트 런타임

데스크톱 실행 환경에서 필요한 저수준 기능은 `NativeHost`가 담당합니다. `native/build_native.sh`로 생성된 공유 라이브러리를 `dynlib`으로 열어 다음 기능을 호출합니다.

- **네이티브 PTY**: Linux와 macOS에서는 `forkpty`와 `TIOCSWINSZ`, Windows에서는 `CreatePseudoConsole` ConPTY로 실제 셸 프로세스를 실행하고 논블로킹 입출력과 창 크기 조절을 처리합니다.
- **고속 자바스크립트 런타임 (`FastJsRuntime`)**: Linux와 macOS에서는 프로세스 내부로 JavaScriptCore FTL JIT 엔진을 직접 로드해 밀리초 미만 지연으로 스크립트를 실행합니다. 해당 라이브러리가 없는 환경에서는 V8 워커로 자동 전환됩니다.
- **네이티브 창 호스트**: Linux는 GTK3와 WebKit2GTK, macOS는 AppKit과 WKWebView, Windows는 Win32와 WebView2를 통해 `upkit`이 생성한 화면을 독립 창으로 띄웁니다.

이 네이티브 계층과 분리된 `HeadlessDriver`를 함께 사용하면, 로컬 개발과 CI 환경 모두에서 디스플레이 서버 유무와 관계없이 동일한 테스트 스위트를 빠르게 실행할 수 있습니다. 다음 단계로 전체 클래스와 함수 시그니처는 [API 레퍼런스](./REFERENCE.md)에서 확인할 수 있습니다.
