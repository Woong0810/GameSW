# 게임 UI·아이템 이미지 자산 기준 폴더

고정 경로: `C:\Users\ChanWoong\Desktop\GameSW\BaseProject_SE\Assets\UI\item_icons`

**이 폴더는 앞으로 이미지가 생성·추가·수정될 때마다 지속적으로 업데이트되는 공용 자산 폴더다.** 게임에 적용하는 작업은 시작할 때마다 이 문서와 해당 버전의 `README.md`·`manifest.json`을 확인하고, 이전에 적용한 이후 추가되거나 변경된 이미지가 있는지 대조한다.

## 현재 적용 기준

선정본은 아래 세 팩을 합쳐 75장이다. 각 팩은 용도에 따라 함께 사용한다.

| 자산 종류 | 현재 기준 | 대응표 | 선정본 |
| --- | --- | --- | ---: |
| 아이템·상점·상태 아이콘 | [v001](v001/README.md) | [manifest](v001/manifest.json) | 42장 |
| 정보창·아이콘 상점·HUD UI 스킨 | [ui_skin/v002](ui_skin/v002/README.md) | [manifest](ui_skin/v002/manifest.json) | 32장 |
| 탐험 안내 종이 배경 | [exploration_guide/v001](exploration_guide/v001/README.md) | [manifest](exploration_guide/v001/manifest.json) | 1장 |

[catalog.json](catalog.json)에 각 팩의 기준 경로를 기록한다. UI 스킨의 자원 바는 사용자의 낡고 바랜 질감 요청을 반영한 `*_worn.png`가 적용 대상이다. 시각 기준은 원작과 스토리 배경을 우선한다. 사용자가 폐기를 요청한 이전 배치용 UI 11장과 시안 5장은 삭제했다. 삭제 내역은 [cleanup_record.json](ui_skin/cleanup_record.json)에 기록한다.

UI v002는 현재의 628×550 2열 정보창과 오른쪽 516×550 아이콘 상점/수리/환전창에 대응한다. 새 이미지 17장과 v001의 변경 없는 공용 이미지 15장을 사용한다. `ui_skin/v001/`에는 현재 사용하는 공용 이미지 15장만 남아 있다. UI 전체 적용 목록은 v002 manifest의 `file`을 따른다. `../v001/` 참조가 있으므로 공용 원본은 보존한다.

## 게임 적용 연결 (2026-10-27)

현재 기능용 게임 축소본은 프로젝트 기준 `SimpleGame/Assets/UI/runtime/`에 별도로 둔다. 원본 PNG와 이 폴더의 원본 manifest는 덮어쓰지 않는다. `Tools/UiAssets/integration.json`이 변환/상태 정렬 기준, `Tools/UiAssets/prepare.py`가 재생성·검사 도구이며, 게임용 `runtime/manifest.json`이 실제 적용 ID·원본 경로/해시·재단 영역·축소 크기·코드 지문을 기록한다. 상세 연결과 갱신 순서는 프로젝트의 `Tools/UiAssets/README.md`를 따른다.

원본 변경 뒤 재생성 → `--check`와 관련 소스/자산 검사 → 사용자 C++ 빌드 및 재실행 순서다. 게임이 켜진 채 파일만 교체해도 캐시가 자동으로 갱신된다고 가정하지 않는다. 후속 기력 시스템 구현으로 준비된 낡은 기력 채움을 정보창/미궁 HUD의 실제 현재값/최대값에 연결했다. 새 이미지 생성 없이 기존 manifest 경로를 유지한다. 구체 동작은 프로젝트의 `PLAYER_STAMINA.md`를 따른다.

## 지속 업데이트 세부 원칙

- 새 이미지 원본은 이 고정 경로 아래에 모은다. 기존 원본을 보존하고 수정본은 새 버전 또는 구별되는 파일명으로 저장한다. 사용자가 폐기를 요청한 이전 이미지는 현재 참조를 확인한 뒤 삭제하고 문서·manifest도 함께 정리한다.
- 이미지를 추가·수정할 때 해당 버전의 `README.md`·`manifest.json`·검사 기록을 함께 갱신한다. 적용 기준 버전이나 자산 구성이 바뀌면 이 문서의 현황도 갱신한다.
- 자산 팩을 추가하거나 기준 경로·선정본 수가 바뀌면 루트 `catalog.json`도 함께 갱신한다. 실제 파일 선택은 각 팩 manifest의 `file`을 따른다.
- 적용 작업은 현재 적용 기준과 자신이 마지막으로 적용한 버전·자산 ID를 대조하여 새 이미지와 수정 이미지를 확인한다. 이미지 변경은 적용 작업을 통해 게임용 축소본과 UI 연결에 반영한다.
- UI 기능이나 배치 코드가 바뀌면 이미지 제작·적용 전에 최신 UI 문서와 레이아웃 헤더를 다시 확인한다. 현재 UI 팩의 `layout_contract.json`·`layout_source_hashes.json`을 비교하고, 오래된 패널이나 제거된 버튼을 새 적용에 섞지 않는다.
- `reserved/`는 미구현 예비 자산이다. 이미지 추가만으로 판매 품목이나 사용 기능을 추가하지 않는다.
- 생성 원본과 게임용 축소본·아틀라스를 구분하고, 게임용 파일을 만들 때 생성 원본을 덮어쓰지 않는다.

## 적용 작업에 전달할 문구

이미지 자산의 기준 폴더는 `C:\Users\ChanWoong\Desktop\GameSW\BaseProject_SE\Assets\UI\item_icons`다. 이 폴더는 앞으로 이미지가 생성·추가·수정될 때마다 지속적으로 업데이트되므로, 적용 작업을 시작할 때마다 루트 README·catalog.json과 각 팩 README·manifest.json을 확인하고 마지막 적용 이후의 추가·수정 자산을 대조한다. 현재 기준은 아이템 아이콘 v001과 UI 스킨 ui_skin/v002다. 현재 기능 문서 INVENTORY_UI.md와 v002의 layout_contract·소스 지문도 대조한다. UI는 2열 정보창+오른쪽 아이콘 서비스창, 아이콘 즉시 사용/거래와 호버 설명 구조를 따른다. 자원 바는 낡고 바랜 *_worn 파일을 유지한다. v002 manifest가 참조하는 v001 공용 이미지 15장도 함께 사용한다. 이전 배치용 UI와 시안 16장은 삭제된 상태다. 기존 이미지 로더를 재사용하고 게임용 크기·소스 여백·필요한 자원 바 클리핑·UI 배치·빌드 리소스 복사를 연결한다. reserved 품목은 제외하며 C++ 빌드와 게임 실행은 사용자가 수행한다.
