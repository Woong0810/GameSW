# UI 자산 적용·갱신

원본은 `Assets/UI/item_icons`이며 선택 버전은 루트 README/catalog를 따른다. 현재 아이템 v001의 42장 중 reserved 5장을 제외한 37장과 UI v002의 32장(그중 v001 공용 원본 15장)을 연결한다. 사용한 원본 파일은 각 manifest의 `file`을 해당 manifest 폴더 기준으로 해석한다. 파일명을 추측하거나 v002 폴더만 복사하지 않는다.

## 재생성

프로젝트 루트에서 Python + Pillow 12.3 이상으로 실행한다. 이 환경의 Python은 `C:/Users/ChanWoong/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe`다.

```powershell
python -B Tools/UiAssets/prepare.py
python -B Tools/UiAssets/prepare.py --check
python -B Tests/UiAssetPipelineTests.py
node Tests/UiAssetRenderTests.js
node Tests/InventoryUiTests.js
```

`--check`는 읽기 전용이며 입력 문서·manifest·원본 PNG·변환 설정·코드·출력 PNG/헤더가 마지막 적용 결과와 다르면 실패한다. PNG는 정확한 바이트 SHA-256, 텍스트는 BOM 제거/줄 끝 LF 정규화 SHA-256으로 비교한다. 줄 끝 변환만으로 재생성을 요구하지 않는다. 원본 제작 기준 해시는 원본 값 그대로 별도 보관한다.

## 생성 결과와 정책

- `SimpleGame/Assets/UI/runtime/*.png`: 게임용 파생본. 원본 수정 없음. 알파 8 미만의 거의 투명한 잡음을 제거한 파생본에서 실제 알파 경계를 계산하고 재단한다. 원본의 표본 경계를 정확한 재단 좌표로 오용하지 않는다.
- 아이콘은 128×128, 6px 안쪽 여백에 비율을 유지해 배치한다. UI는 논리 크기의 2배가 기본이며 지도/가변 툴팁은 설정의 별도 크기를 따른다. 리샘플링은 premultiplied alpha에서 수행하고 기존 로더용 straight RGBA로 돌려 검은 테두리 번짐을 줄인다.
- 정상/호버/선택/눌림/비활성 프레임은 같은 출력 크기로 맞춘다. 런타임 그리기는 모두 실제 레이아웃 사각형을 공유하고 이미지의 투명 여백을 클릭 영역으로 쓰지 않는다.
- 정보창 생성 원본의 분할선은 밝기 프로파일로 찾아 현재 340/14/274 열과 42/6/502 행에 맞춘다. 이 캘리브레이션 좌표도 manifest에 기록한다. 배치 헤더가 제작 기준과 달라지면 자동 적용을 중단하고 최신 계약/제작 기준 갱신을 요구한다.
- `SimpleGame/UiAssets.generated.h`: 안정된 asset ID → 게임 경로, 원본 manifest의 TownGoods/GearId/장비 슬롯/ShopKind 대응을 자동 생성한다. 이 파일을 직접 편집하지 않는다. 새 미구현 상품을 임의 등록하지 않도록 카탈로그와 실제 enum의 불일치를 거부한다.
- `SimpleGame/UiAssets.h`: 기존 캐시를 쓰는 이미지/9분할/자원 바 공용 표시. `PrototypeUiImage.cpp`의 WIC 로더와 `m_uiImages`를 재사용하고 누락 파일 실패도 캐시한다. 매 프레임 디스크/JSON 해석은 없다.
- 자원 채움은 모두 `_worn`에서 만든다. 화면 채움 너비와 텍스처 U 끝을 함께 잘라 줄어든 비율을 표시한다. HP/기력/포만감/내구도는 실제 현재값/최대값이다. HP 최근 피해 표시도 같은 낡은 채움에 틴트를 적용한다. 기력은 후속 `PlayerStamina::State`에 연결했으며 정보창과 미궁 HUD의 실제 잔량을 표시한다. 도시의 정보창은 보존된 잔량과 정지 상태를 보여준다. `PLAYER_STAMINA.md` 참고.
- `runtime/manifest.json`: 실제 적용 원본/해시/경계/출력 크기/상태 그룹/코드 지문과 보류 사항을 기록한다. 현재 전체 파생본 RGBA 합은 약 36 MiB이며 전부 로드하면 mipmap 포함 약 48 MiB다. 필요한 이미지부터 로드/캐시한다. 원본 고해상도 74장을 실행 폴더로 복사하지 않는다.

## 런타임 연결 범위

아이템/마석/돈/장비/빈 슬롯/상점 분류, 횃불 켜짐·꺼짐, 출혈·마비독·허기·내구도 0 표식을 연결한다. 정보창·상점·수리·환전·세부 스탯·호버·메시지·대화·미궁 HUD/지도/상호작용 표시를 현재 위치에 입힌다. 버튼 눌림은 실제 왼쪽 버튼 상태이며 마우스 이탈/포커스 해제로 해제한다. 클릭 사용/착용/해제/1개 거래, 환전 확인, 스크롤과 키 배정은 유지한다. reserved 물품이나 기관의 새 기능은 추가하지 않는다.

VS 프로젝트에 두 UI 헤더와 파생본을 등록하고 `CopyPrototypeResources`에서 PNG/manifest만 `$(OutDir)Assets/UI/runtime`으로 복사한다. Python을 C++ 빌드에 끼워 넣지 않으므로 파생본도 커밋한다. 원본이 바뀌면 위 재생성을 먼저 실행하고 사용자가 빌드/게임 재실행으로 확인한다.

## 검증 한계

실제 배치 헤더의 8개 해상도 좌표, 이미지 경로/해시/RGBA/픽셀 경계, 상태 크기, reserved 제외, 바 클리핑·9분할 수식, 캐시/복사 연결과 기존 거래/상태이상 검사를 수행한다. 축소 PNG 자체의 시각 검토는 실제 OpenGL 화면 검증을 대신하지 않는다. C++ 빌드·게임 실행은 사용자가 수행한다.
