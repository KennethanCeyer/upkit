# 레이아웃과 위젯 가이드

데스크톱 애플리케이션은 창 크기가 수시로 바뀌고, 여러 패널과 목록을 동시에 표시해야 합니다. 이 가이드에서는 `upkit`의 순수 `up` 레이아웃 엔진으로 화면 영역을 계산하는 방법과, 선언형 위젯을 조합해 폼과 커맨드 팔레트를 구성하는 절차를 다룹니다.

## 1. Flexbox와 Grid 영역 계산

`layoutComputeFlex`는 컨테이너 사각형 `Rect` 안에 자식 항목을 행 또는 열 방향으로 배치합니다. 각 항목은 `LayoutItem(id, basis, grow, minSize, maxSize, crossSize)`로 크기를 지정합니다.

```up
import Rect, LayoutItem, FlexDirection, JustifyContent, AlignItems, layoutComputeFlex from upkit.core.layout

bounds = Rect(0.0, 0.0, 1280.0, 720.0)
items = [
    LayoutItem("sidebar", 240.0, 0.0, 180.0, 320.0, 720.0),
    LayoutItem("workspace", 400.0, 1.0, 320.0, 0.0, 720.0)
]
boxes = layoutComputeFlex(bounds, FlexDirection.Row, JustifyContent.Start, AlignItems.Stretch, 0.0, items)
```

여유 공간은 `grow`가 0보다 큰 항목에 비례해 배분되며, `maxSize`가 설정된 항목은 지정된 상한을 넘지 않습니다. 격자 배치가 필요할 때는 `layoutComputeGrid`에 열 개수와 행 높이를 전달하면 동일한 `ComputedBox` 목록을 얻을 수 있습니다.

## 2. 재귀 분할창과 히트 테스트

터미널이나 코드 편집기처럼 사용자가 임의로 화면을 좌우 또는 상하로 쪼개는 구조는 `SplitNode` 트리로 표현합니다. 단말 노드는 `SplitNode(id, paneId)`로 만들고, 분기 노드는 `splitMakeBranch(id, axis, ratio, first, second)`로 연결합니다.

```up
import Rect, SplitAxis, SplitNode, splitMakeBranch, layoutComputeSplit, layoutHitTest from upkit.core.layout

left = SplitNode("n1", "pane-1")
topRight = SplitNode("n2", "pane-2")
bottomRight = SplitNode("n3", "pane-3")
right = splitMakeBranch("b2", SplitAxis.Vertical, 0.5, topRight, bottomRight)
root = splitMakeBranch("b1", SplitAxis.Horizontal, 0.45, left, right)

boxes = layoutComputeSplit(root, Rect(0.0, 0.0, 1200.0, 800.0), 4.0)
hitPane = layoutHitTest(boxes, 850.0, 620.0)
```

`layoutComputeSplit`은 분할 비율 `ratio`를 0.1에서 0.9 범위로 제한하고 `minPanePx` 하한을 지켜 어느 패널도 화면 밖으로 사라지지 않도록 보장합니다. 반환된 박스 목록을 `layoutHitTest`에 넘기면 포인터 좌표에 해당하는 패널 식별자를 바로 찾을 수 있습니다.

## 3. 대용량 목록을 위한 가상 스크롤

로그 뷰어나 터미널 스크롤백처럼 항목이 수만 건에 달하는 경우 전체 노드를 DOM에 그리면 메모리와 프레임 시간이 급격히 늘어납니다. `layoutVirtualWindow`는 현재 `scrollTop`과 뷰포트 높이, 여유 항목 수 `overscan`을 입력받아 실제로 렌더링할 `[startIdx, endIdx)` 구간과 `offsetY`를 반환합니다.

## 4. 폼 검증과 커맨드 팔레트

설정 화면이나 입력 폼에서는 `validateRequired`, `validateLength`, `validateRange` 함수를 조합해 저장 전에 사용자 입력을 점검합니다. 모든 검증 함수는 `ValidationResult(ok, message)`를 반환하므로 오류 메시지를 입력 필드 아래에 그대로 표시할 수 있습니다.

명령어 수가 많은 앱에는 `uiCommandPalette`를 활용합니다. 내부적으로 `fuzzyScore`가 완전 일치, 접두사 일치, 부분 문자열 일치, 연속 문자 일치 순서로 가중치를 계산해 검색어와 무관한 항목을 걸러 줍니다.

다음 가이드인 [테마와 미디어 가이드](./theming_and_media.md)에서는 라이트/다크 디자인 토큰과 클립보드 미디어 위젯을 다루겠습니다.
