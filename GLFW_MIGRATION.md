# FreeGLUT → GLFW 전환

2026-11-03. FreeGLUT 기반 기준 커밋은 `91e4fb7`이다. 창/입력/컨텍스트/메인 루프를 GLFW 3.5.1로 전환했다. **에이전트는 C++ 빌드·게임 실행·실측 FPS 검사를 수행하지 않았다.** 소스/설정/산술 검증으로 실제 성능 무저하를 확정하지 않는다.

## 의존성과 빌드

[ThirdParty/GLFW/README.md](ThirdParty/GLFW/README.md)의 공식 패키지 353개 파일, 라이선스/출처/해시 및 정적 빌드 프로젝트를 저장소에 포함한다. 솔루션/ProjectReference가 사용자 빌드 때 GLFW를 함께 컴파일한다. x86/x64 × Debug/Release를 모두 지원하고 CRT를 게임과 맞춘다. 경로는 프로젝트 기준 상대 경로이며 CMake/vcpkg/다운로드/시스템 GLFW 설치가 필요 없다. 기존 GLEW는 유지하며 FreeGLUT 헤더·import library·런타임 DLL 8개와 링크/복사를 제거했다. 기존 빌드 출력 폴더에 남은 미사용 DLL까지 임의로 삭제하지 않는다.

이식 대상은 기존 Windows 개발/실행 환경이다. OpenGL 3.3을 지원하는 그래픽 드라이버와 기존 VS C++/SDK는 필요하다. GLFW의 다른 플랫폼 소스를 동봉했다는 사실이 게임 렌더러의 Win32 의존성까지 제거했다는 뜻은 아니다.

## 창·렌더링·수명

- 기존 1280×800, OpenGL 3.3 core, RGBA8, depth24, double buffer를 요청한다. 추가 MSAA는 요청하지 않는다. GLEW 초기화는 컨텍스트를 current로 만든 뒤 수행한다.
- 렌더러/게임 로직/셰이더/인스턴싱/생성 예산/게임 시계는 바꾸지 않는다. 렌더러 크기는 초기 및 실제 framebuffer callback의 픽셀 크기를 사용한다.
- 창 크기와 framebuffer 크기를 별도로 캐시한다. 마우스 입력은 `floor(cursor × framebuffer/window)`로 변환해 클릭/호버/조준/휠이 렌더러와 같은 좌표를 쓴다. 같은 크기 callback이나 0×0 최소화 callback에는 렌더 타깃을 재생성하지 않는다. DPI 변경 시 실제 framebuffer가 바뀌면 한 번 갱신한다.
- ESC는 기존 수면/대화/정보창 처리 이후에만 종료한다. 닫기 버튼·ESC·렌더러 초기화 실패·모델 검사 조기 종료 모두 RAII 수명 관리로 GPU 소유자를 먼저 파괴하고 창/컨텍스트·GLFW를 종료한다.
- 기존 `--player-model-smoke`, `--player-city-smoke`, `--night-companion-test` 인수를 유지한다. 모델 캡처는 숨긴 창의 실제 framebuffer 크기로 출력하며 정상 게임 루프에서는 실행하지 않는다.

## 입력

- GLFW 키 callback의 press/release를 사용한다. 반복 이벤트는 무시하고 unknown/범위 밖 키를 거부한다. 키 상태는 문자보다 물리 키를 기준으로 보관해 Shift를 중간에 놓거나 Caps Lock/IME가 바뀌어도 WASD 해제가 누락되지 않는다. 문자 입력 UI를 새로 추가하지 않는다.
- WASD, 왼쪽 Shift 달리기, Tab 정보창, M 지도, J/Shift+J 관찰, F 대화, B 수면, 숫자 메뉴, +/-·키패드 +/- 속도, [/] 노출, F1~F12를 유지한다. 시간 배속은 도시와 미궁의 오른쪽 상단 버튼으로 조절한다.
- 좌/우클릭·Ctrl 고의 공격·UI 클릭 우선·버튼 눌림/해제를 유지한다. 클릭 시 현재 커서를 다시 조회하며 정지한 커서 아래 카메라가 움직일 때도 매 프레임 조준을 갱신한다.
- 휠은 소수 누적 후 완성된 한 칸씩 처리한다. 한 이벤트의 처리는 최대 8칸으로 제한하며 인벤토리가 소비한 휠은 줌으로 전달하지 않는다. 수평 휠은 기존처럼 사용하지 않는다.
- focus callback에서 이동 키/버튼/호버/휠 누적을 해제한다. 포커스 복귀 시 오래 지난 시간을 한 번에 시뮬레이션하지 않는다. 마우스 이탈은 호버/버튼을 해제한다.

## 성능을 위한 루프

- 활성 프레임은 `glfwPollEvents` → 업데이트 1회 → 렌더 1회 → `glfwSwapBuffers` 1회다. 추가 16ms sleep/고정 타이머 cap/정상 프레임의 `glFinish`/`glReadPixels`를 넣지 않는다. 기존 dt 상한 0.05초를 유지한다.
- 기본 VSync 요청 1, F11로 0/1 전환. 직접 WGL 확장을 부르는 대신 GLFW API를 쓴다. 드라이버/컴포지터가 무시할 수 있어 로그는 `VSYNC REQUEST`로 표시한다. VSync off에서는 양보만 하며 강제 sleep을 추가하지 않는다.
- 비활성 창만 최대 30ms 이벤트 대기, 최소화/0×0 상태는 최대 100ms 이벤트 대기 후 렌더/업데이트를 생략한다. 종료/포커스 복귀 이벤트는 대기를 깨운다.
- F10의 기존 FPS/frame/max·CPU update/render/swap·draw call·triangle·instance·NPC/경로 비용 지표를 유지하고 `EVENTS` ms를 추가한다. 렌더러 패스나 GPU 설정을 몰래 낮춰 성능을 맞추지 않는다.

## 사용자가 수행할 빌드·플레이 확인

1. VS 2022에서 네 구성 Debug/Release × x86/x64 빌드. GLFW 프로젝트가 먼저 빌드되고 `glfw3.lib`를 링크하는지 확인한다. 새 폴더/다른 Windows PC에서도 절대 경로·GLFW 설치·DLL 누락 오류가 없어야 한다.
2. 창 닫기/ESC, 대화 중 ESC, Tab 닫기, 수면 기상, Alt+Tab 중 WASD/Shift/좌클릭 상태 해제, 최소화/복귀, 크기 변경/최대화, DPI 100/125/150/200%와 모니터 이동을 확인한다.
3. 좌/우클릭 공격, Ctrl 공격, 아이콘 클릭/호버/드래그 없는 사용, 휠의 인벤토리 소비·지도 줌, +/-와 키패드, 시간 배속 버튼, Shift+J와 F1~F12를 확인한다. 프레임버퍼와 다른 DPI에서도 클릭 위치가 맞아야 한다.
4. 성능 비교는 **Release x64, 같은 실제 framebuffer 픽셀 크기, 같은 장소/카메라/시간 정지 상태, 같은 인스턴싱·후처리·VSync 요청**으로 수행한다. DPI 때문에 픽셀 수가 달라진 결과를 프레임워크 비용으로 비교하지 않는다.
5. 각 버전을 충분히 워밍업하고 도시/밀집 NPC/미궁에서 각각 F10 로그를 30~60초 수집한다. VSync on/off를 구분하고 평균 FPS뿐 아니라 최대 frame ms·update/render/swap/event 비용·draw/triangle/instance 수를 비교한다. 과거 실행 파일 또는 별도 체크아웃을 사용하고 작업 파일을 덮어쓰지 않는다.
6. 같은 설정에서 반복적으로 FPS 5% 이상 저하나 눈에 띄는 스파이크가 생기면 양쪽 로그·framebuffer 크기·드라이버 설정·장소를 비교해 원인을 조사한다. 5%는 조사용 임시 기준이며 무저하 보증 수치가 아니다. 에이전트는 이 비교를 대신 실행하지 않았다.

## 오프라인 검증

`Tests/GlfwInputTests.js`는 생산 입력 helper의 키/좌표/휠 산술과 key callback 상태 전이를 JS로 옮겨 검사한다. `Tests/GlfwMigrationTests.py`는 공식 파일 353개 해시/라이선스/Win32 소스 목록/프로젝트 네 구성/상대 경로/의존성 제거를 검사한다. 기존 JS 검사와 UI 원본/파생본 검사를 함께 수행한다. 모델링 도구의 FreeGLUT 입력 소스 검사도 새 연결 기준으로 갱신했지만 해당 도구의 전체 애니메이션 계산은 이번 검증 범위가 아니다.

이번 변경의 검증 결과:

- `Tests/*.js` 18개 파일 통과. 새 입력 검사는 Shift가 바뀐 키 해제, 반복 입력 무시, 포커스 차단, DPI 좌표/범위 처리, 소수 휠 누적을 포함한다.
- `Tests/GlfwMigrationTests.py` 4개, `Tests/UiAssetPipelineTests.py` 3개 테스트 통과.
- `Tools/UiAssets/prepare.py --check` 통과. 원본/게임용 PNG는 바꾸지 않고 변경된 입력 소스의 연결 지문만 갱신했다.
- 공식 파일 353개 모두 커밋 대상이며 파일별 SHA-256이 배포 패키지와 일치한다. 소스/프로젝트에 활성 FreeGLUT 참조가 없고 `git diff --check`를 통과했다.

위 검사는 C++ 컴파일·링크·실제 입력 이벤트·화면·GPU 성능 검증을 대체하지 않는다. 빌드와 실행 비교는 위 수동 확인 절차로 사용자가 수행한다.

참고: [공식 소스 배포](https://www.glfw.org/download), [직접 컴파일 매크로/구성](https://www.glfw.org/docs/latest/compile.html), [입력과 이벤트 처리](https://www.glfw.org/docs/latest/input_guide.html), [창/프레임버퍼와 컨텍스트 수명](https://www.glfw.org/docs/latest/window_guide.html).
