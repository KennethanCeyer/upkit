# 테마와 미디어 가이드

`upkit`의 시각 계층은 그림자를 배제한 평면 표면 대비, 무채색 중심 팔레트, Remix Icons 전용 아이콘 체계, 그리고 이미지/오디오/비디오 인라인 렌더링을 중심으로 설계되었습니다. 이 문서에서는 테마 토큰을 적용하고 확장하는 방법과 클립보드 기반 미디어 위젯을 연결하는 방법을 정리합니다.

## 1. 라이트/다크 디자인 토큰

모든 색상은 하드코딩하지 않고 `ThemeSpec`에서 생성하는 CSS 사용자 정의 변수를 참조합니다. `ThemeRegistry`는 다음 6종의 기본 테마를 포함합니다.

- `sungmin-dark` / `sungmin-light`: 캔버스, 보조 표면, 강조 표면의 단계적 대비로 위계를 표현하는 기본 무채색 테마입니다.
- `up-minimal-dark` / `up-minimal-light`: 터미널과 문서 화면에 맞춰 대비를 정돈한 미니멀 테마입니다.
- `monochrome-ink`: ANSI 16색 출력까지 무채색 톤으로 통일한 집중 모드 테마입니다.
- `nord-slate`: 차분한 슬레이트 배경을 선호하는 환경을 위한 다크 테마입니다.

외부에서 정의한 테마 JSON을 불러오려면 `ThemeRegistry.loadFromJson`을 호출합니다. 형식이 깨졌거나 `id` 필드가 빠진 입력에는 `nil`을 반환하므로 앱이 종료되지 않고 기본 테마를 유지합니다.

## 2. 디자인 규칙 정적 감사

컴포넌트 스타일이나 렌더링 결과에 그림자(`box-shadow`, `drop-shadow`, `text-shadow`)나 이모지가 섞이지 않았는지 자동으로 검증할 수 있습니다. `designAuditCss`와 `HeadlessDriver.auditDesignCompliance`를 테스트에 포함하면 회귀를 빌드 단계에서 바로 차단할 수 있습니다.

```up
issues = drv.auditDesignCompliance()
assertEq(len(issues), 0)
```

## 3. 클립보드 미디어와 확대 라이트박스

`platform.platform` 모듈은 파일 확장자와 MIME 타입을 분석해 `ClipboardKind.Image`, `ClipboardKind.Audio`, `ClipboardKind.Video`, `ClipboardKind.File`, `ClipboardKind.Text`로 분류합니다. 클립보드에서 전달된 Data URI는 `platformClipboardFromDataUri`로, 로컬 미디어 파일은 `platformClipboardFromFile`로 `ClipboardPayload` 객체를 생성합니다.

생성된 페이로드는 대응하는 위젯으로 즉시 렌더링합니다.

- **이미지 (`uiImageView` + `uiMediaLightbox`)**: 썸네일 크기를 `maxW`, `maxH`로 제한해 인라인으로 표시하고, 클릭 이벤트에 라이트박스 열기 액션을 연결합니다. `uiMediaLightbox`는 25%에서 400% 범위의 배율 제어를 지원합니다.
- **오디오 (`uiAudioPlayer`)**: 파일 제목과 재생 시간, 표준 오디오 컨트롤을 하나의 평면 카드로 묶어 표시합니다.
- **비디오 (`uiVideoPlayer`)**: 인라인 재생 컨트롤과 확장 모달 액션을 함께 제공합니다.

이 미디어 파이프라인은 이후 `upterm`의 터미널 스크롤백 인라인 미디어 렌더링과 확장 카드 표시에도 그대로 사용됩니다. 이어서 [네이티브 호스트와 테스트 가이드](./native_and_testing.md)에서 PTY와 자바스크립트 런타임, 헤드리스 E2E 테스트 구성을 살펴보겠습니다.
