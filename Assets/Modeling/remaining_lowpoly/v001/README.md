# 라프도니아 5·7구역과 수정동굴 애셋

[제작 요청서](../../REMAINING_ASSET_BRIEF.md)에 맞춰 GLB 54개를 만들었다. 신규 모델은 53개이며 외곽 성벽 1개는 v003 몸체를 변형했다. 기존 GLB 23개는 카탈로그에서 원본 경로로 연결한다. NPC 3등신 몸체 파츠 6개는 Blender의 장착 검토용이다. 이 패키지는 제작본으로 보관한다.

- [Blender 편집 원본](remaining_library.blend)에서 `ASSET_LIBRARY` 장면의 `ASSET_*` 컬렉션으로 개별 모델을 편집하고 `REVIEW_*` 장면으로 조합을 확인할 수 있다.
- [애셋 및 조합 카탈로그](catalog.json)에 GLB 상대 경로, 실측 치수, 메시 이름, 피벗, 장착점과 조합 예시 31개를 기록했다. 신규·변형 파일은 `city/` 44개와 `cave/` 10개다.
- 개별 모델을 비교하려면 [도시 1](previews/contact_city_1.png), [도시 2](previews/contact_city_2.png), [도시 3](previews/contact_city_3.png), [수정동굴](previews/contact_cave.png), [재사용](previews/contact_reuse.png) 비교판을 연다. 각 칸에 실측 치수를 표시했다.
- [웹툰 참고 개정 4종](previews/11_webtoon_reference_assets.png)은 차원광장 포털, 2층 포털 표시, 바닥 마석, 정수의 확대 렌더다.

## 제작 범위와 조합

| 대상 | 카탈로그에서 찾을 모델 및 조합 | 조합 미리보기 |
| --- | --- | --- |
| 7구역 외곽 성벽 | `city_outer_wall` 몸체·상단 마감, `ref_CityWall` 원본, `wall_three_modules` 접합 예시 | [성벽 3구간](previews/08_tile_seams.png) |
| 차원광장 | `city_dimension_gate` 바닥 소용돌이·광막·번개·입자, `city_portal_inlay` 원형 문양, `notice_party`, `notice_cave` | [차원광장](previews/02_dimension_square.png) |
| 신전 정원 | `temple_garden_gate`, `temple_lantern_pillar`, `temple_inlay`, `temple_flowers_short`, `temple_flowers_long`, `temple_topiary_assembled`. 낮은 담, 생울타리, 봉헌석과 수반은 `ref_Wall4m`, `ref_Hedge`, `ref_OfferingStone`, `ref_Basin`을 재사용한다. | [돌문과 정원](previews/03_temple_garden.png) |
| 마탑 앞마당 | `mage_forecourt_pillar`, `mage_forecourt_bench`. 마탑 벤치의 석재 다리와 목재 좌판을 따로 만들었다. | [도시 개별 모델 1](previews/contact_city_1.png), [도시 개별 모델 2](previews/contact_city_2.png) |
| 승강장 | `carriage_team_ordinary`, `carriage_team_noble`, `station_waiting`, `notice_fares`, `station_luggage_stack`. 말과 마구는 두 마차가 공유하고, 짐 더미는 기존 상자와 새 포대를 조합한다. | [마차와 말](previews/01_station_teams.png), [승강장·거리 소품](previews/04_street_fixtures.png) |
| 시장과 도매·물류 | `market_stall_assembled` 천막·가판대·사과·빵·허브, `market_bench_barrel`, `cargo_pallet_stack`, `ref_Handcart` | [시장·거리 소품](previews/04_street_fixtures.png) |
| 길드·환전소·행정청·상점 | `notice_guild`, `notice_branch`, `guild_sign` 벽걸이 틀·표식, `exchange_awning`, `exchange_counter`, `civic_shelter_with_bench`, `shop_display_assembled` | [거리 소품](previews/04_street_fixtures.png), [개별 모델 2](previews/contact_city_2.png) |
| 공방과 주거 주변 | `workshop_assembly` 차양과 기존 `ref_Anvil`, `ref_Worktable`, `workshop_forge` 화덕과 불씨, `stacked_firewood`, `laundry_line` | [공방·거리 소품](previews/04_street_fixtures.png) |
| 경비와 미궁 탐험가 | `guard_kit`은 v003 `NPC_UPPER_016_Guard`·`NPC_HEADWEAR_002_OpenHelm`과 전투 v001 `steel_spear` 조합이다. `explorer_kit`은 `steel_mace`를 오른손에 장착한다. | [NPC 장비 장착](previews/07_npc_equipment.png) |
| 수정동굴 지형 소품 | `cave_obelisk`, `cave_crystal_cluster`, `cave_small_rock_1`~`3`, `cave_pool_assembled`, `cave_floor2_portal` | [기념비·수정·웅덩이·포탈](previews/05_cave_landmarks.png) |
| 수정동굴 덫과 드롭 | `cave_goblin_trap`, `cave_trap_triggered`, `cave_magic_stone`, `cave_essence_wisp` | [덫 설치·발동과 드롭](previews/06_cave_drops.png) |
| 반복 포장과 통로 | `city_road_repeat`, `city_sidewalk_repeat`, `city_crossing_paving`, `city_plaza_tile`, `cave_floor_repeat`, `cave_wall_repeat` | [도시 포장](previews/09_surface_modules.png), [동굴 바닥·벽](previews/10_cave_surfaces.png) |

## 좌표와 파츠 연결

- 1단위는 1m다. GLB는 +Y 위·+Z 정면, Blender는 +Z 위·−Y 정면이다. 카탈로그의 `dimensions_m`, `bounds_xyz_m`, `pivot_xyz_m`, `position_m`은 모두 GLB 축의 X·Y·Z 순서다. 치수는 기본 배치 상태에서 측정했다.
- 바닥형 애셋의 루트는 접지면 중앙이다. 벽·차양·간판·게시판 표면처럼 상대 위치에 배치하는 모델은 해당 카탈로그의 배치 또는 장착 정보를 사용한다. 마구는 말의 바닥 원점을 공유하며, 기존 무기는 원본 손 파지 피벗을 보존한다.
- 신규 GLB에는 애셋 ID를 이름으로 쓰는 루트와 `애셋ID__파츠명`, `애셋ID__anchor_장착점명`의 자식 노드가 있다. `parts[].node`로 개별 동작 대상을 고른다. 한 마차의 바퀴 네 개처럼 여러 노드가 같은 메시를 공유할 수 있다. `reused` 항목은 파일에서 `source_root_nodes`, `source_mesh_names`로 찾는다.
- `assembly_recipes[].instances`에는 `asset_id`, `translation_m`, `scale_xyz`, `yaw_deg`가 있다. 회전의 양수 방향은 +Y를 기준으로 +Z가 +X 쪽을 향한다. `state`가 지정된 덫은 동일한 루트에서 상태 회전을 적용한다. `review`가 이름에 붙은 조합과 Blender 검토 장면의 전체 배치는 외형 확인용이다. 실제 월드 위치는 제작 요청서에 연결된 배치 데이터를 따른다.
- 재질 기본색으로 나무, 석재, 철과 천을 구분했다. 포탈, 수면·잔물결, 수정 빛, 등불·화덕, 정수 꼬리는 `effect_role`이 있는 파츠를 따로 처리할 수 있다. 게시판의 표시선은 게임에서 안내문을 넣을 자리다.

## 치수와 상태 확인

| 항목 | 시각 모델 기준 |
| --- | --- |
| 외곽 성벽 | 반경 1,040m에서 1° 간격의 배치를 사용한다. 접합 간격 18.151194m, 몸체 길이 18.251194m로 끝단이 합계 0.10m 겹친다. 본체는 높이 30m·두께 4m이며 상단 마감은 Y29m 부근에서 시작해 Y30.5m까지 올라간다. 상단 양 끝은 0.5°씩 맞댄다. |
| 도시 포털 | 바닥 소용돌이 지름 8.4m, 광막 높이 7.1m, 정면 +Z. 기존 지름 28m 광장 문양 위에서 겹침을 피하도록 조합 위치를 Y+0.019m에 둔다. `vortex_surface`는 발광 바닥, `light_column_axis`는 상승 효과의 장착점이다. |
| 신전과 마탑 | 신전 돌문의 기둥 중심 간격 4.4m·보 밑 높이 3.6m, 등불 폭과 깊이 1.30m·높이 3.55m, 원형 문양 지름 5.2m. 화단 바닥은 9×3m와 18×2.6m, 정형수 받침은 2.2×2.2m에 높이 0.40m. 마탑 기둥은 1.8×1.8m에 높이 3m, 벤치는 폭 4m에 높이 0.68m다. |
| 마차와 승강장 | 일반 마차는 천막과 말 한 필, 귀족 마차는 단단한 지붕과 말 두 필이다. 바퀴 축은 +X 방향, 좌석은 `driver_hips`, 말과 견인 연결은 `horse_*_ground`와 `trace_*`를 쓴다. 기존 축 높이 0.76m를 유지하고 시각 모델의 철 테두리 반지름을 0.76m로 잡아 지면에 닿게 했다. 승강장 차양은 공칭 16×8m다. |
| NPC 장비 | 검토 장면의 오른손 파지점은 `[0.425, 0.785, 0.045]`다. 원본 2.22m 창은 경비 배치 예시에서 Y축만 1.55배로 늘려 바닥에 세운다. 메이스는 원본을 비균등 스케일해 손에서 끝까지 약 0.78m로 맞춘 예시다. 메이스의 실제 위치와 회전에는 기존 NPC 자세의 `weaponGrip`과 공격 단계의 회전을 쓴다. |
| 오벨리스크·수정·웅덩이 | 기념비 받침 지름 6m·높이 10.2m. 수정의 주결정은 2.3m이며 `shard_scale_origin`을 기준으로 생성 높이에 맞춰 수정과 빛 파츠를 함께 조절한다. 웅덩이 예시는 30° 경계 돌 12개와 별도 수면으로 구성한다. 불규칙한 물가에는 기존 시드에서 생성된 경계점을 사용한다. 원형 예시의 반경 4.5m를 기준으로 수면과 돌의 X·Z를 같은 비율로 맞춘다. |
| 동굴 포털·덫·드롭 | 2층 포털은 폭 4.6m·높이 6m, 에너지 중심은 Y3m다. 덫 바닥판은 0.90×0.75m, 발동 시 양 턱을 각 피벗에서 GLB Z축 기준 +66°·−66° 회전하고 각각의 이빨도 같은 각도로 회전한다. 마석은 0.72×0.355×0.555m다. 정수의 코어·상승 띠·입자는 공통 피벗 Y0.84m를 쓴다. |
| 포장과 동굴 모듈 | 도로 12×6m, 인도 2.5×4m, 교차로 12×12m, 광장 4×4m, 동굴 바닥 6×6m. 동굴 벽은 X축 기준 6m 단위이며 벽의 요철은 통행면 Z0 뒤로 들어간다. 기존 생성 지형에 맞춰 각 표면을 배치한다. |

GLB의 실측 경계, 메시·노드 이름과 피벗, 원본 참조, 성벽과 웅덩이 이음 좌표를 검증했다. Blender의 정적 조립 장면과 렌더로 장착 위치와 상태별 외형을 확인했다. 충돌, 이동 경로, 상호작용과 전투 판정은 게임의 기존 데이터가 담당한다.

## 포털·마석·정수의 웹툰 레퍼런스

공식 네이버웹툰 《게임 속 바바리안으로 살아남기》의 컷을 기준으로 로우폴리 외형을 개정했다. 회차와 컷의 위치는 카탈로그의 `visual_reference`에도 기록했다. Blender의 `REVIEW_REFERENCE_*` 장면에서 네 모델을 확대해 볼 수 있다.

| 모델 | 컷에서 확인한 특징과 3D 적용 | 공식 회차 |
| --- | --- | --- |
| [차원광장 포털](previews/details/city_dimension_gate.png) | 입장 직전 보이는 원형 소용돌이, 분홍빛 보라색 번개와 세로 광선을 바닥·광막·번개 파츠로 만들었다. 효과의 폭과 높이는 프로젝트 배치에서 가져왔다. | [2화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=2) |
| [2층 포털 표시](previews/details/cave_floor2_portal.png) | 비요른과 에르웬이 진입하는 컷의 청백색 빛, 물결과 입자를 반영했다. 빛에 가려진 외곽은 프로젝트의 세로 범위에 맞춰 불규칙한 에너지 경계로 설계했다. | [9화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=9) |
| [마석](previews/details/cave_magic_stone.png) | 첫 고블린 처치 직후 바닥에 떨어진 붉은색·분홍색 마석의 납작한 윤곽과 기울어진 반사면을 반영했다. 폭은 이전 모델과 같은 0.72m다. | [3화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=3) |
| [정수](previews/details/cave_essence_wisp.png) | 고블린 궁수의 정수가 보이는 컷의 흰 중심광, 푸른 불꽃과 둘레를 감싸며 올라가는 빛의 띠를 반영했다. | [11화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=11) |
