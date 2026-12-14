# 네이티브 호스트와 테스트 가이드

GUI 툴킷이 실제 데스크톱 앱으로 동작하려면 운영체제의 창 시스템, 가상 터미널, 그리고 확장 스크립트 엔진과 안전하게 통신해야 합니다. 이 가이드는 `upkit`의 네이티브 브리지 빌드 방법과 `HeadlessDriver`를 활용한 E2E 테스트 전략을 설명합니다.

## 1. 네이티브 브리지 빌드

`native/upkit_native.c`는 외부 GUI나 자바스크립트 개발 헤더를 요구하지 않습니다. 시스템에 설치된 런타임 공유 라이브러리를 실행 시점에 `dlopen` 또는 `GetProcAddress`로 조회하기 때문에 `zig cc`만으로 세 플랫폼 모두 빌드할 수 있습니다.

```bash
./native/build_native.sh
```

빌드가 끝나면 플랫폼에 맞춰 `libupkit_native.so`(Linux), `libupkit_native.dylib`(macOS), `upkit_native.dll`(Windows)이 `native/` 디렉터리에 생성됩니다. 다른 경로에 배포할 때는 환경 변수 `UPKIT_NATIVE_LIB`로 라이브러리 위치를 지정할 수 있습니다.

## 2. 네이티브 PTY 제어

`NativeHost`는 `up`의 `dynlib`을 통해 C 함수를 안전하게 호출하며, 반환된 C 문자열은 즉시 현재 `up` 어휘 범위로 복사되어 메모리 누수 없이 해제됩니다.

```up
host = NativeHost("./native")
sid = host.ptySpawn("/bin/zsh", "/tmp")
host.ptyResize(sid, 120, 40)
host.ptyWrite(sid, "echo hello\n")
chunk = host.ptyRead(sid)
host.ptyClose(sid)
```

`ptyRead`는 논블로킹 모드로 동작하므로 셸 출력이 없을 때 호출 스레드가 멈추지 않습니다. 세션이 끝난 뒤에는 `ptyClose`를 호출해 파일 디스크립터와 자식 프로세스를 정리합니다.

## 3. 고속 자바스크립트 런타임 (`FastJsRuntime`)

확장 기능을 자바스크립트로 실행할 때 `FastJsRuntime`은 먼저 프로세스 내부에서 JavaScriptCore FTL JIT 엔진을 초기화합니다. 별도의 외부 프로세스 기동 비용 없이 함수 호출당 밀리초 미만으로 실행되며, 스크립트 내부에서 예외가 발생해도 호스트 프로세스에 영향을 주지 않고 `JsEvalResult.ok == false`로 격리됩니다.

JavaScriptCore를 사용할 수 없는 환경에서는 V8 워커 경로로 자동 전환되어 동일한 `eval` 인터페이스를 유지합니다. 사용이 끝나면 `shutdown()`을 호출해 컨텍스트를 해제합니다.

## 4. 헤드리스 E2E 테스트와 커버리지

`HeadlessDriver`는 실제 창을 띄우지 않고도 화면 마운트, 클릭, 텍스트 입력, 플랫폼별 단축키, 미디어 붙여넣기, HTML 렌더링, 디자인 규칙 감사를 한 번에 검증합니다.

```bash
up test --coverage tests/
up lint src/ tests/ examples/
```

`up test`는 각 `test` 블록이 끝날 때마다 `memLive() == 0` 검사를 자동으로 수행합니다. 따라서 기능 검증과 동시에 모든 위젯과 네이티브 브리지 호출에 메모리 누수가 없는지 매 실행마다 확인할 수 있습니다.
