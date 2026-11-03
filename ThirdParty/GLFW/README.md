# GLFW 3.5.1

2026-11-03. [공식 배포 페이지](https://www.glfw.org/download)의 소스 패키지 전체를 `3.5.1/`에 수정 없이 포함했다. 헤더·Windows/다른 플랫폼 소스·상위 CMake 파일·문서·예제·검사·동봉 의존성·라이선스까지 **353개 파일**이다. 출처 URL, 아카이브 SHA-256 및 파일별 SHA-256은 `source_manifest.json`에 기록했다. 원본 라이선스는 `3.5.1/LICENSE.md`이며 동봉 의존성 라이선스도 패키지에 보존한다.

프로젝트 전용 `GLFW.vcxproj`는 이 패키지의 Win32 백엔드를 정적 라이브러리로 만든다. 상위 소스는 변경하지 않았고 이 MSBuild 프로젝트만 별도 작성했다. 소스 목록은 상위 `3.5.1/src/CMakeLists.txt`의 공통/Windows/Win32 선택과 일치시킨다. 사용 매크로는 `_GLFW_WIN32`이며 GLFW DLL용/사용자 헤더용 매크로를 라이브러리 컴파일에 넣지 않는다.

## 다른 Windows PC에서 빌드

- 기존 게임과 동일하게 Visual Studio 2022의 Desktop development with C++/v143 및 Windows SDK 10이 필요하다.
- `SimpleGame.sln`을 열어 SimpleGame을 시작 프로젝트로 빌드한다. Debug/Release × x86/x64 네 구성을 모두 연결했다. 게임 `.vcxproj`만 빌드해도 `ProjectReference`가 GLFW를 먼저 빌드하고 라이브러리를 링크한다.
- Debug는 `/MDd`, Release는 `/MD`로 게임/GLFW CRT를 맞춘다. 출력은 `build/<Win32|x64>/<Debug|Release>/glfw3.lib`와 별도 중간 폴더이며 생성물은 Git에서 제외한다.
- **GLFW의 외부 설치·vcpkg·CMake 실행·인터넷 다운로드·별도 DLL 복사는 필요하지 않다.** 정적 라이브러리는 이 저장소의 전체 소스에서 사용자 빌드 시 생성한다. 미리 빌드한 다른 컴파일러용 `.lib`를 섞지 않는다.
- 기존 GLEW 헤더/Win32·x64 import library/런타임 DLL은 `SimpleGame/Dependencies`의 저장소 파일을 계속 사용한다. FreeGLUT 의존성은 제거했다.
- GLFW 자체의 다른 OS 소스도 동봉하지만, 게임 렌더러의 Win32 폰트/WIC 등은 그대로다. 게임 전체의 Linux/macOS 포팅을 완료한 것으로 해석하지 않는다.

## 갱신·검증

공식 소스 패키지를 새 버전 폴더에 풀고, 출처/해시·21개 Win32 컴파일 파일·헤더 include 경로·입력 상수·프로젝트 등록·검사를 함께 갱신한다. 빌드 중 다운로드나 `update_mappings` 실행은 하지 않는다. `mappings.h`는 배포 패키지의 파일을 그대로 사용한다.

`.gitattributes`로 상위 353개 파일의 개행 변환을 막아 새 체크아웃에서도 아카이브 바이트와 일치시킨다. 해당 경로의 원본 공백도 수정하지 않는다. `Tests/GlfwMigrationTests.py`는 전체 파일 해시·누락/추가·라이선스·네 구성·소스 목록·링크/복사 경로를 검사하며 C++ 빌드/실행은 하지 않는다.

입력/수명/프레임 루프 변경 및 사용자가 수행할 성능 비교 절차는 프로젝트 루트 `GLFW_MIGRATION.md`를 따른다.
