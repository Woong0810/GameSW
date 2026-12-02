# 3D 모델 적용 인수인계

이 문서는 게임 코드에 연결한 모델, 좌표와 피벗 기준을 정리한다. 플레이어 상세 모델, 라프도니아 v003, 전투 v001을 렌더러와 빌드 복사 설정에 연결했다. C++ 빌드와 실제 장면 검증은 사용자 확인 단계다.

| 적용 범위 | 현재 상태 | 사용할 파일과 데이터 |
| --- | --- | --- |
| 플레이어 상세 3D 모델 | PLY2 몸체·텍스처를 기존 리그에 연결했다. | [player.mesh](../../SimpleGame/Assets/Characters/player.mesh), [텍스처 GLB 원본](../Characters/player_hunyuan/uv_rebuild_v012/character.glb), [리그·걷기·달리기 원본](../Characters/player_hunyuan/rig_v005/README.md) |
| 도시·미궁 NPC | 파츠와 남녀·직업 레시피를 게임에서 조합한다. | [라프도니아 v003](rafdonia_lowpoly/v003/README.md) · 복원 커밋 `966083da`, [파츠 카탈로그](rafdonia_lowpoly/v003/part_catalog.json), [조합 예시](rafdonia_lowpoly/v003/npc_examples.json), `parts/*.glb` |
| 도시 건물·소품과 자연물 | 기존 배치를 사용하는 위치에 v003 외형을 연결했다. | 라프도니아 v003 [환경 카탈로그](rafdonia_lowpoly/v003/environment_catalog.json), `environment/*.glb` |
| 미궁 몬스터 4종, 무기·방패 7종 | 게임 코드 연결 완료. | [전투 모델 v001](combat_lowpoly/v001/README.md) · 제작 커밋 `0fe3709d`, [카탈로그](combat_lowpoly/v001/catalog.json), `monsters/*.glb`, `weapons/*.glb` |
| 5·7구역 추가 구조물·소품, NPC 장비 조합, 1층 수정동굴 구조물·표면·드롭 | 모델 제작 완료, 게임 미적용. | [추가 애셋 v001](remaining_lowpoly/v001/README.md), [카탈로그와 조합](remaining_lowpoly/v001/catalog.json) |
| 1·2층 미궁 바닥, 권역 지형·소품, 몬스터·교체 장비 | 제작 완료, 새 패키지 게임 미적용. | [미궁 애셋 v001](labyrinth_lowpoly/v001/README.md), [텍스처·모델·동작 카탈로그](labyrinth_lowpoly/v001/catalog.json) |

각 카탈로그의 `file`은 해당 카탈로그 폴더 기준이다. 버전별 `.blend`는 편집 원본이며, GLB에는 검토용 카메라나 바닥을 포함하지 않았다. [전투 모델 비교판](combat_lowpoly/v001/previews/equipment_scale.png)과 [몬스터 렌더](combat_lowpoly/v001/previews/monsters.png)는 적용 후 외형을 대조할 때 쓰는 Blender 렌더다.

## 공통 가져오기 기준

- 1 단위는 1m다. Blender 좌표는 +Z 위, −Y 정면이고 GLB 좌표는 +Y 위, +Z 정면이다. Blender 벡터 `[x,y,z]`는 GLB에서 `[x,z,-y]`다. GLB 좌표나 노드 변환을 한 번 읽고 별도로 Blender 축 변환을 반복 적용하지 않는다.
- GLB의 노드와 메시 이름, 노드의 부모 기준 변환과 재질 색을 보존한다. 전투 몬스터는 파츠 메시 정점이 각 파츠 피벗 기준으로 저장돼 있다. 루트 아래 자식 노드의 이동값까지 적용해야 몸이 조립된다. 검토 카탈로그의 `pivot_blender_xyz_m`은 Blender 기준 참고값이다.
- 런타임에서 GLB를 바로 읽을지 기존 형식으로 미리 변환할지는 게임 쪽 구현에 맞춰 결정한다. 현재 도끼 로더는 `EQP1` 전용이라 GLB 파일을 복사하거나 확장자만 바꾸는 것으로 연결되지 않는다. 변환 방식을 택하면 현재 렌더러에서 면별 색을 보존할 수 있게 GLB의 PBR 기본색을 전달한다.
- 모델은 공유 캐시로 관리한다. 기존 코드 도형은 로드 실패 시 대체 외형으로 쓸 수 있다. 모델 파일은 `Assets/Modeling`의 제작본과 실행 파일 옆 런타임 배포본을 구분하고, 필요한 런타임 파일만 [프로젝트 복사 설정](../../SimpleGame/SimpleGame.vcxproj)에 연결한다.

## 플레이어 상세 3D 모델

- [`PreparePlayerModel`](../../SimpleGame/PrototypePlayerModel.cpp)이 [`player.mesh`](../../SimpleGame/Assets/Characters/player.mesh)의 `PLY2` 메시와 RGBA 텍스처를 읽는다. 본과 가중치 검사를 통과한 몸체를 기존 애니메이션에 연결하고, 파일이 없거나 호환되지 않으면 `BoxPlayerModel::Vertices()`로 대체한다. [플레이어 제작·런타임 기록](../../SimpleGame/Assets/Characters/README.md)에 포맷과 재생성 방법이 있다.
- `player.mesh`는 +Y 위·+Z 정면에 발이 원점인 **단위 키** 모델이다. 기존 플레이어 렌더에서 2.10m를 한 번 적용한다. 메시의 11개 본 테이블을 현재 `player.walk`, `player.run`, `player.attack`과 대조하고, 본 순서·가중치·UV를 보존한다.
- 기존 손 장착과 애니메이션을 이어 쓸 수 있는지 확인한다. 도끼 등 주무기는 오른손, 방패는 왼손이다. 몸 텍스처를 장착 무기 쪽에 공유하지 않도록 몸과 무기의 텍스처 경로를 확인한다. 메시 로드에 실패하면 기존 상자형 외형으로 표시한다.
- 대기, 걷기, 달리기, 좌·우 공격, 방패 착용, 피격·수면에서 발이 바닥에 닿고 무기가 손에 붙는지 확인한다. 플레이어 충돌, 공격 판정, 장비 크기는 기존 값을 유지한다.

## 무기와 방패

| 현재 식별자 | 전투 모델 v001 파일 | 길이 또는 폭 × 높이 |
| --- | --- | ---: |
| `GearId::Axe` | 기존 [axe.mesh](../../SimpleGame/Assets/Equipment/axe.mesh) · [axe.blade](../../SimpleGame/Assets/Equipment/axe.blade) | 2.00m |
| `GearId::Sword` | `weapons/steel_sword.glb` | 1.78m |
| `GearId::Spear` | `weapons/steel_spear.glb` | 2.22m |
| `GearId::Mace` | `weapons/steel_mace.glb` | 1.54m |
| `GearId::Hammer` | `weapons/steel_hammer.glb` | 1.66m |
| `GearId::IronShield` | `weapons/iron_shield.glb` | 0.80 × 1.00m |
| `GearId::SteelShield` | `weapons/steel_shield.glb` | 약 0.85 × 1.02m |
| 고블린 단검 | `weapons/goblin_dagger.glb` | 0.58m |

- 첫 연결 지점은 [장비 렌더러 `DrawPlayerEquipment`와 `PrepareTestEquipment`](../../SimpleGame/PrototypeEquipment.cpp), 호출부는 [플레이어 장착 렌더](../../SimpleGame/PrototypeScene.cpp)다. 두 방패의 공통 `EquipmentKind::Shield`를 구분하려면 [`GearId` 또는 보조손의 방패 재질](../../SimpleGame/PlayerStats.h)을 전달한다.
- GLB의 `(0,0,0)`은 손바닥 파지 중심이다. 축은 +Y가 자루 및 길이 방향이며, 방패의 앞면은 +Z다. 주무기는 오른손, 방패는 왼손이 기준이다. 기존 `EquipmentTransform`이 손 본과 파지 위치를 담당한다. 플레이어 키 2.10m는 손 위치 계산에만 들어가며, 새 모델 자체에는 **추가 배율 1.0**을 쓴다. 도끼 원본 전용 2.25배를 곱하면 지나치게 커진다.
- 새 무기의 끝 위치와 기존 임시 모델용 `PlayerBlade` 좌표는 다르다. 예를 들어 GLB에서 검 끝은 파지점 기준 +Y 1.48m이며 현재 검 판정 표본은 +Y 1.18m까지다. 우선 외형만 연결하고 기존 공격 판정과 도끼 `axe.blade`는 유지한다. 잔상과 날을 정렬할 필요가 있으면 화면용 표본과 피해 판정 표본을 구분해 검토한다.

## 미궁 몬스터

| `CrystalCaveLayout::Monster` | 전투 모델 v001 파일 | 전체 높이 |
| --- | --- | ---: |
| `Goblin` (0) | `monsters/goblin.glb` | 1.30m |
| `Gnome` (1) | `monsters/gnome.glb` | 1.28m, 머리 덮개 포함 |
| `Ghoul` (2) | `monsters/ghoul.glb` | 1.95m |
| `BladeWolf` (3) | `monsters/blade_wolf.glb` | 1.65m, 등 칼날 포함 |

- 연결 지점은 [`BuildCaveMonsters`](../../SimpleGame/PrototypeCrystalCave.cpp)다. 위치·방향·조명·은폐·피격·사망 연출을 쓰는 기존 Actor에서 도형이 그려지는 부분을 교체한다. 분리 메시와 로컬 피벗은 제공되며 본, 피부 가중치, 애니메이션 클립은 없다. 기존 [`MonsterAttack::Sample`](../../SimpleGame/MonsterAttack.h)의 포즈를 연결할 때 몸통과 팔다리, 아래턱의 피벗으로 변형을 확인한다.
- 루트 원점은 지면 중앙이다. 노움의 몸 높이와 덮개, 늑대의 몸 높이와 등 칼날은 구분한다. 치수 근거는 [`CharacterDimensions.h`](../../SimpleGame/CharacterDimensions.h)다. 외형 높이를 기존 충돌이나 공격 범위로 자동 환산하지 않는다.
- 고블린 모델에 `MON_GOBLIN_HeldDagger`가 별도 노드로 들어 있다. 그 노드를 쓰거나 독립 단검 GLB를 손에 붙이는 방식 중 하나를 선택한다. 움직임을 붙일 때는 오른손 노드와 함께 따라가도록 한다.

### 전투 v001 적용과 확인

- [변환 도구](../../Tools/Blender/prepare_combat_models.py)가 카탈로그의 GLB를 미터 축척의 CMV1 메시로 구운다. [런타임 매니페스트](../../SimpleGame/Assets/Combat/v001/manifest.json)에 소스 해시, 변환 결과 해시, 파츠 이름과 피벗이 들어 있다. `python Tools/Blender/prepare_combat_models.py --check`로 원본과 런타임 메시가 맞는지 읽기 전용으로 확인한다. 빌드에는 `SimpleGame/Assets/Combat/v001/*.mesh`만 복사한다.
- 살아 있는 몬스터는 화면에 보이는 개체만 종별로 모아 공유 GPU 메시를 그린다. 공격 자세와 걷기는 제작본 파츠 피벗을 사용한다. 고블린의 단검은 내장 노드를 오른팔에 연결했다. 죽는 동안의 반투명 처리와 먼지 샘플은 같은 모델을 기존 CPU 경로로 전달한다. 모델을 읽지 못하면 기존 도형을 사용한다.
- 새 빌드에서 `Tab`으로 검·창·메이스·망치와 철·강철 방패를 번갈아 착용해 손 위치와 크기를 확인한다. 방패는 메이스 또는 망치와 조합하거나 단독 착용할 수 있다. 미궁에서 `G`로 권역을 순회하며 고블린의 단검, 노움의 은폐와 횃불 노출, 구울의 팔 움직임, 칼날 늑대의 아래턱과 사망 먼지를 확인한다. 기존 공격 판정과 새 모델의 날 끝 위치에는 차이가 날 수 있다.
- 외형 적용 여부는 콘솔의 `[COMBAT MODEL] steel_sword.mesh draw=v001` 같은 행에서 확인할 수 있다. 각 모델을 실제 그리기 경로에 올릴 때 한 번만 표시한다. 기존 도형 경로는 `draw=procedural-fallback`으로 표시한다.

## 조립식 NPC

- NPC의 렌더 경로는 [도시 `DrawNpcs`](../../SimpleGame/PrototypeNpcs.cpp)와 [미궁 `DrawCaveExplorers`](../../SimpleGame/PrototypeCavePopulation.cpp)다. 기존 `appearance` 0~7과 `female` 값을 `appearance_index`와 `gender_index`에 대응시킨다. 직업과 외형을 분리하고 예시의 `npc_id`는 샘플 식별자로만 쓴다.
- `parts`의 번호는 슬롯 안의 안정 인덱스다. `(slot,index)`로 카탈로그를 조회하고 0은 미착용으로 해석한다. 투구 1·2는 머리카락 0을 쓴다. `npc_parts.glb`를 카탈로그로 사용할 때 개별 GLB와 중복 로드하지 않는다. 발밑 원점으로 정렬된 파츠를 겹쳐 조립하고 모든 파츠에 같은 `scale_xyz`를 적용한다. 배열은 Blender 기준이므로 GLB 배율은 `[x,z,y]`다. 기존 Actor의 키 보정과 같은 배율을 두 번 적용하지 않는다.
- 상의·하의의 `BodyFit_F` 모프는 예시에서 남성 0, 여성 1이다. GLB 기본 가중치는 0이므로 모프를 실행 시 처리하거나 필요한 두 형상을 미리 구워 변환한다. 피부·의복 팔레트 번호도 레시피에 따로 있다. 머리카락·모자·꼬리는 카탈로그 호환 조건을 따른다.

## 건물·자연·소품

- 환경의 연결 지점은 [`PrototypeBuildingLibrary`와 `BuildingPlacement`](../../SimpleGame/PrototypeBuildingLibrary.h)다. 환경 카탈로그의 키 또는 메시 이름에서 기존 건물 배치 키로 대응표를 만든다. 상점·주택 1개를 먼저 대조해 발밑 원점, 문 방향·폭, 바닥과 지붕 높이를 확인한다. 기존 건물 배치·보행·가림에 영향을 주는 충돌 경계를 함께 대조한 뒤 해당 모델의 나머지 인스턴스를 교체한다.
- 일반 건물에는 목재 널 지붕을 적용한다. [신전](../../SimpleGame/PrototypeTempleBlock.cpp)과 [마탑](../../SimpleGame/PrototypeMageTowerBlock.cpp)은 각 시설의 전용 석조 모델을 해당 블록에 연결한다. 완성 건물의 기존 지붕·간판·차양이 새 메시와 겹치지 않는지 확인하고, 문과 상호작용 위치를 유지한다.
- 자연물 14개는 `Rock01~03`, `GrassClump01~02`, `Shrub01~02`, 나무 5종, `CropPatch`, `Hedge`다. 도시 나무 생성은 [`PrototypeWorld::Tree`](../../SimpleGame/PrototypeWorld.cpp), 신전 정형수는 [신전 블록](../../SimpleGame/PrototypeTempleBlock.cpp), 미궁 장식 바위는 [`BuildCaveChunk`](../../SimpleGame/PrototypeCrystalCave.cpp)가 확인 지점이다. 실제 사용하는 장면의 배치 위치·높이·밀도를 따라 연결하고, 지형·미궁 통로와 자원이나 충돌 판정은 기존 값을 유지한다.
- 소품은 기존 배치와 동일한 발밑 기준으로 우물·벤치·상자·수레 등을 대응시킨다. `environment_library.glb` 또는 개별 GLB 중 하나를 사용하고, 새 배치가 필요한 자연물·소품은 기존 장면의 동선을 확인한다.

### 플레이어·라프도니아 적용 확인

- [변환 도구](../../Tools/Blender/prepare_rafdonia_models.py)가 개별 GLB에서 환경 모델 46개와 NPC 파츠 87개를 읽고, 상의·하의는 여성 체형의 변형까지 구운다. [런타임 매니페스트](../../SimpleGame/Assets/Rafdonia/v003/manifest.json)에 원본과 변환 결과의 해시를 남긴다. `python Tools/Blender/prepare_rafdonia_models.py --check`로 다시 검증할 수 있다.
- 빌드는 `Assets/Rafdonia/v003/geometry.pack`을 실행 파일 옆에 복사한다. 파츠·환경 메시를 공유하고, 화면에 보이는 NPC의 조합과 자세를 캐시한다. 일반 건물, 신전, 마탑에는 완성된 외형을 쓰므로 별도의 지붕·문·창문 모듈을 한 번 더 얹지 않는다. 이동과 상호작용은 기존 장애물과 출입구를 기준으로 한다.
- 새 빌드에서 콘솔의 `[PLAYER] Loaded PLY2 body`와 `[RAFDONIA] Loaded v003 geometry`를 확인한다. 대기·걷기·달리기·공격에서 손과 발을 확인하고, 5·7구역의 상점·길드·여관·신전·마탑에서 문과 NPC의 상호작용 위치를 살핀다. 미궁에서는 탐험가의 이동·수면·사망 자세와 암석을 확인한다.

## 라프도니아·수정동굴 추가 v001

- [제작본](remaining_lowpoly/v001/README.md)의 GLB 54개를 [변환 도구](../../Tools/Blender/prepare_remaining_models.py)로 처리한다. 물체는 48개 메시로 굽고, 덫 발동 자세를 같은 GLB의 턱 피벗으로 구워 1개 더 만든다. 반복 표면 6개는 원본 메시에서 색상 팔레트를 추출해 기존 도시·동굴 지형에 적용한다.
- [런타임 매니페스트](../../SimpleGame/Assets/Remaining/v001/manifest.json)에 소스와 팩 해시, 모델 키, 변환 방식이 있다. `python Tools/Blender/prepare_remaining_models.py --check`로 다시 대조한다. 빌드가 실행 파일 옆 `Assets/Remaining/v001/geometry.pack`에 팩을 복사하고, 로더가 읽으면 콘솔에 `[REMAINING] Loaded v001 geometry, 49 shared source meshes.`가 표시된다.
- 7구역 차원광장·외곽 성벽과 마탑 앞, 두 구역의 신전·승강장 및 시장·공방·길드의 소품을 기존 위치에서 볼 수 있다. 차원광장 경비병은 v003 경비 복장과 전투 v001 창을 쓰고, 미궁 탐험가 메이스도 전투 v001을 재사용한다. 수정동굴에서는 기념비, 수정 군집, 웅덩이, 2층 포털, 고블린 덫, 마석·정수를 확인한다.
- 성벽·마차·시장 가판대의 불투명 모델은 공용 GPU 메시로 묶는다. 포털과 정수의 반투명 파츠는 기존 깊이 정렬 경로를 사용한다. 천막 천, 말과 바퀴는 현재 배치의 고정 자세다. 웅덩이는 기존 시드의 불규칙한 물가에 맞춰 변형한다.

## 다음 채팅에 붙여넣을 요청 예시

> `Assets/Modeling/INTEGRATION.md`를 읽고 플레이어 상세 3D 모델과 라프도니아 v003의 도시·미궁 NPC, 건물·소품·자연 애셋을 게임에 적용해줘. 이미 연결한 몬스터·무기·방패와 기존 배치, 충돌, 전투 판정은 유지해줘. 적용할 모델의 연결 지점과 로드 실패 시 대체 외형도 확인해줘. C++ 빌드와 게임 실행은 내가 할 테니 적용한 파일과 화면에서 확인할 항목을 알려줘.
