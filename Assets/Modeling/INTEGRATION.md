# 3D 애셋 가이드

플레이어, 라프도니아, 미궁의 3D 애셋 제작본과 게임 적용 기준을 정리한다. 아래 표의 적용 상태에서 제작본과 런타임 연결 여부를 확인할 수 있다. C++ 빌드와 실제 플레이 검증은 별도 단계다.

| 적용 범위 | 현재 상태 | 사용할 파일과 데이터 |
| --- | --- | --- |
| 플레이어 상세 3D 모델 | PLY2 몸체·텍스처를 기존 리그에 연결했다. | [player.mesh](../../SimpleGame/Assets/Characters/player.mesh), [텍스처 GLB 원본](../Characters/player_hunyuan/uv_rebuild_v012/character.glb), [리그·걷기·달리기 원본](../Characters/player_hunyuan/rig_v005/README.md) |
| 도시·미궁 NPC | 파츠와 남녀·직업 레시피를 게임에서 조합한다. | [라프도니아 v003](#종족별-남녀-조립식-모델-v003) · 복원 커밋 `966083da`, [파츠 카탈로그](rafdonia_lowpoly/v003/part_catalog.json), [조합 예시](rafdonia_lowpoly/v003/npc_examples.json), `parts/*.glb` |
| 도시 건물·소품과 자연물 | 기존 배치를 사용하는 위치에 v003 외형을 연결했다. | 라프도니아 v003 [환경 카탈로그](rafdonia_lowpoly/v003/environment_catalog.json), `environment/*.glb` |
| 미궁 몬스터 4종, 무기·방패 7종 | 게임 코드 연결 완료. | [전투 모델 v001](#미궁-몬스터와-무기-모델-v001) · 제작 커밋 `0fe3709d`, [카탈로그](combat_lowpoly/v001/catalog.json), `monsters/*.glb`, `weapons/*.glb` |
| 5·7구역 추가 구조물·소품, NPC 장비 조합, 1층 수정동굴 구조물·표면·드롭 | 게임 코드 연결 완료 (`8c28b569`). | [추가 애셋 v001](#라프도니아-57구역과-수정동굴-애셋), [카탈로그와 조합](remaining_lowpoly/v001/catalog.json) |
| 1·2층 미궁 바닥, 권역 지형·소품, 몬스터·교체 장비 | 바닥 텍스처, 환경, 2층 몬스터 외형·동작, 장착 장비와 벤시 효과음 연결. | [미궁 애셋 v001](#미궁-12층-로우폴리-애셋), [텍스처·모델·동작 카탈로그](labyrinth_lowpoly/v001/catalog.json) |
| 플레이어 고블린 정수 덫 | 설치·발동 자세를 런타임 팩에 적용. | [플레이어 고블린 정수 덫](#플레이어-고블린-정수-덫) |
| 원거리 장비와 전투 마법 | 활·석궁·화살·화살통·지팡이·전투 효과와 활 발사 후 자세를 게임에 연결했다. | [사냥용 활·화살·NPC 장비·전투 효과](#원거리-장비와-전투-마법-v001) |
| 라프도니아 1·6구역 | 카르논 왕궁과 공공 대로, 노움트리 관개·농촌, 키아르비스 외부 공간과 지역 주민 외형을 게임에 연결했다. | [카르논·노움트리·키아르비스](#라프도니아-16구역-외부-애셋-v001) |

각 카탈로그의 `file`은 해당 카탈로그 폴더 기준이다. 버전별 `.blend`는 편집 원본이며, GLB에는 검토용 카메라나 바닥을 포함하지 않았다. [전투 모델 비교판](combat_lowpoly/v001/previews/equipment_scale.png)과 [몬스터 렌더](combat_lowpoly/v001/previews/monsters.png)는 적용 후 외형을 대조할 때 쓰는 Blender 렌더다.

## 제작본과 미리보기

- [미궁 1·2층 바닥·환경·몬스터](#미궁-12층-로우폴리-애셋)
- [플레이어 고블린 정수 덫](#플레이어-고블린-정수-덫)
- [원거리 장비와 전투 마법](#원거리-장비와-전투-마법-v001)
- [라프도니아 1·6구역 외부 애셋](#라프도니아-16구역-외부-애셋-v001)
- [도시 5·7구역과 수정동굴 추가 애셋](#라프도니아-57구역과-수정동굴-애셋)
- [라프도니아 v003 조립식 NPC와 환경](#종족별-남녀-조립식-모델-v003)
- [기본 미궁 몬스터와 무기·방패](#미궁-몬스터와-무기-모델-v001)
- [게임 적용 및 검수](#게임-적용-및-검수)
- [제작 기준과 레퍼런스 기록](#제작-기준과-레퍼런스-기록)

## 미궁 1·2층 로우폴리 애셋

[미궁 애셋 제작 목록](#12층-미궁-애셋-제작-목록)을 기준으로 제작했다. 지형·소품 20개, 움직이는 몬스터와 장비 변형 17개, 교체용 장비 4개를 개별 GLB로 제공한다. 바닥과 경계 텍스처는 PNG 20장이고, 벤시 울음은 WAV 1개다. 기존 파일 21개는 카탈로그의 상대 경로로 재사용한다.

- [Blender 편집 원본](labyrinth_lowpoly/v001/labyrinth_library.blend) · `ASSET_LIBRARY`에 원본 컬렉션, `REVIEW_*`에 조합과 카메라가 있다.
- [전체 카탈로그](labyrinth_lowpoly/v001/catalog.json) · 파일, 치수, 정면과 원점, 메시·부모 노드, 피벗, 장착점, 동작, 기존 원본 경로가 들어 있다.
- [바닥 타일](labyrinth_lowpoly/v001/previews/01_floor_materials.png) · [권역 경계](labyrinth_lowpoly/v001/previews/02_region_transitions.png) · [환경 모델 1](labyrinth_lowpoly/v001/previews/09_props_1.png) · [환경 모델 2](labyrinth_lowpoly/v001/previews/09_props_2.png)
- [몬스터 북·동](labyrinth_lowpoly/v001/previews/10_monsters_1.png) · [몬스터 남·서](labyrinth_lowpoly/v001/previews/10_monsters_2.png) · [교체 장비](labyrinth_lowpoly/v001/previews/11_modular_equipment.png) · [벽두더지·벤시 키 포즈](labyrinth_lowpoly/v001/previews/12_motion_studies.png) · [벤시 울음 WAV](labyrinth_lowpoly/v001/audio/banshee_wail.wav)

### 납품 범위

| 권역 | 바닥 PNG | 환경, 몬스터, 장비 | 조합 |
| --- | --- | --- | --- |
| 1층 수정동굴 | 청회색 암반, 물가 젖은 암반, 깨진 석판·잔돌 투명 오버레이 | `f1_wall_foot`, `f1_wall_pebbles`. 기존 동굴 벽, 작은 바위, 수정 군집, 웅덩이, 기념비 재사용 | [바닥과 벽 접합](labyrinth_lowpoly/v001/previews/03_crystal_floor.png) |
| 북 · 고블린 숲 | 낙엽 흙, 다져진 흙, 뿌리 이끼, 혼합 마스크 | 별무리 천장, 큰 나무, 수관 무리, 덤불, 덫 낙엽 덮개. 고블린 검사와 궁수, 굽은 칼·짧은 활·화살통 | [숲](labyrinth_lowpoly/v001/previews/04_goblin_forest.png) · [별무리 천장 안쪽](labyrinth_lowpoly/v001/previews/08_forest_star_ceiling.png) |
| 동 · 짐승의 소굴 | 협곡 암반, 밟혀 닳은 길, 너덜, 혼합 마스크 | 직선 절벽, 45° 절벽, T자 갈림길, 굴 입구와 내부 바위. 거대칼날늑대, 벽두더지, 샤벨타이거, 웨어울프, 불카르 | [협곡과 굴](labyrinth_lowpoly/v001/previews/05_beast_lair.png) |
| 남 · 망자의 땅 | 검은 진흙, 다져진 검은 길, 얕은 물가, 혼합 마스크 | 무너진 벽과 석조 잔해, 얕은 물막, 지표 안개. 스켈레톤, 벤시와 울음, 키메라 울프, 데스핀드 | [폐허와 몬스터](labyrinth_lowpoly/v001/previews/06_land_of_dead.png) |
| 서 · 바위 사막 | 고운 모래, 자갈 모랫길, 마른 암반, 혼합 마스크 | 암봉, 무너진 석벽, 부러진 기둥, 지면 먼지. 타락한 노움, 코볼트, 코볼트 방패병, 스톤골렘, 거석병, 샌드맨 | [사막과 몬스터](labyrinth_lowpoly/v001/previews/07_rock_desert.png) |

### 원작 참고와 게임용 디자인

| 대상 | 자료에서 확인한 특징 | 참고한 장면과 회차 |
| --- | --- | --- |
| 수정동굴 | 어두운 청회색 바닥과 드러난 암반. 보이는 조명색은 기존 수정광이 담당한다. | [공식 웹툰 3화](https://comic.naver.com/webtoon/detail?titleId=808482&no=3) |
| 고블린 숲 | 별무리처럼 보이는 높고 어두운 천장, 수관과 흙길. 긴 귀와 마른 몸은 기존 고블린 모델에 이어 갔다. 검사의 칼날은 약 60cm, 궁수는 작고 하프처럼 보이는 활을 쓴다. | [공식 웹툰 10화](https://comic.naver.com/webtoon/detail?titleId=808482&no=10) · [11화](https://comic.naver.com/webtoon/detail?titleId=808482&no=11) · [소설 12화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/12) · [13화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/13) |
| 짐승의 소굴 | 좁은 길 양옆의 높은 절벽과 벼랑에 난 굴, 해당 권역의 몬스터 출현을 확인했다. | [소설 50화](https://www.pyg-kit.com/en/books/barbar-olarak-oyunda-hayatta-kalmak/chapters/18716) |
| 망자의 땅 | 검은 진흙과 석조 폐허, 앙상한 나무, 스켈레톤의 드러난 갈비뼈, 벤시의 울음. 데스핀드에는 붉은 눈, 검게 늘어진 옆머리, 어깨뿔과 한쪽 팔에 붙은 뼈·살 방패, 반대쪽의 굽은 칼날을 반영했다. | [공식 웹툰 19화](https://comic.naver.com/webtoon/detail?titleId=808482&no=19) · [20화](https://comic.naver.com/webtoon/detail?titleId=808482&no=20) · [소설 23화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/23) · [30화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/30) |
| 바위 사막 | 암석 사막과 타락한 노움·코볼트 계열·골렘·거석병·샌드맨의 출현을 확인했다. | [소설 89화](https://www.pyg-kit.com/en/books/barbar-olarak-oyunda-hayatta-kalmak/chapters/20833) |

원작 소설은 [네이버 시리즈 연재](https://series.naver.com/novel/detail.series?productNo=6037518)이며, 위 소설 링크는 문장 확인에 사용한 공개 번역본이다. 동·서쪽 일부 몬스터는 출현 기록과 종 특징까지 확인했다. 불카르의 등 돌기, 광물이 드러난 타락 노움, 두 석상 계열의 비율과 샌드맨의 모래층, 벤시의 청색 반투명 수의는 작은 화면에서 개체를 구분하기 위한 게임용 디자인이다. 수치·서쪽 배치·재질색은 제작 문서와 로우폴리 화면을 기준으로 정했다. 웹툰 컷과 원본 삽화는 납품물에 포함하지 않았다.

### 적용 기준

- GLB는 +Y 위·+Z 정면, 1단위 1m다. `dimensions_m`은 X·Y·Z 순이며 `local_pivot_m`과 장착점은 기록된 부모 노드를 기준으로 한다. `joint_*`를 통해 몸체와 장비가 함께 움직인다. 지면형은 접지면 중앙, 쥐는 장비는 파지점, 화살통은 등 장착점이다.
- 바닥의 색 PNG는 sRGB 512², 마스크는 선형 값, 1층 석판·잔돌은 RGBA다. 월드 X/Z를 각 `repeat_m`으로 나눠 샘플링하면 청크가 달라도 타일 위상이 유지된다. 마스크는 경계 전체를 대체하는 텍스처가 아니라 권역·통행로 가중치를 흔드는 스칼라 값으로 쓴다. 1층과 북·남 바닥의 주 반복 크기는 6m, 동·서 바닥은 8m, 1층 오버레이는 3m다. 바닥에 수정광, 횃불과 그림자를 굽지 않았다.
- 1층 벽 밑동의 연결점 간격은 6m다. 바닥의 작은 돌은 장식으로 반복할 수 있다. 2층 직선 절벽의 연결점 간격은 18m다. 굽은 절벽은 반경 15m, 45°이며 `join_left`·`join_right`를 이웃 방향에 맞춘다. T자 모델에는 3개 출구 기준점이 있다. 굴 입구는 폭 약 4.3m, 높이 약 4m의 시각 개구부와 앞·뒤 기준점을 갖는다.
- 덫의 낙엽은 기존 덫과 원점을 공유한다. 발동하면 덮개를 숨기거나 날리도록 `effect_role`을 적었다. 수면·안개·먼지는 알파 블렌딩이 필요한 개별 메시다. 별무리 천장은 배경이며 발광점이 지면 조명에 영향을 줄 필요는 없다.
- 장비를 바꿔 사용할 때 북쪽 고블린은 기존 몸체 메시를 공유한다. 타락한 노움은 기존 외형에 재질과 광물 파츠를 조합했고, 거대칼날늑대는 기존 늑대 파츠를 재사용했다. 독립 GLB에는 즉시 확인할 수 있도록 각각의 기본 장비와 동작을 포함했다. 검사·궁수와 방패병의 장비 GLB도 따로 있다.
- 몬스터 GLB는 이름 있는 강체 관절 노드를 애니메이션한다. `Idle`·`Move`와 종류별 전투 동작을 제공한다. 벽두더지는 `DigSurge`·`BurrowAndClimb`, 벤시는 `Wail`, 고블린 궁수는 `DrawAndRelease`, 데스핀드는 `ShieldSlash`를 사용한다. Blender에서는 해당 모델의 관련 NLA 트랙을 활성화해 수정할 수 있다. 벤시 `wail_origin`은 `Wail`에 연결할 48kHz 모노 효과음의 발원점이다.
- 이 패키지는 시각·음향 제작본이다. 기존 지형, 보행 높이와 충돌, 스폰·전투 판정, 폐쇄 시각은 런타임 데이터가 맡는다. [미궁 애셋 v001 게임 적용과 확인](#미궁-애셋-v001-게임-적용과-확인)에 런타임 연결 범위를 기록했다.

## 플레이어 고블린 정수 덫

고블린이 놓는 덫의 사각 바닥판, 양쪽 턱과 이빨을 재사용하고 고블린 정수의 연두색에 맞췄다. 청록빛 바닥판 위에 반투명한 마법 턱을 얹고, 바닥 각인·중앙 정수핵·위로 흐르는 마법 띠와 입자를 독립 메시로 만들었다.

- [플레이어용 GLB](essence_trap/v001/player_goblin_essence_trap.glb) · [Blender 원본](essence_trap/v001/essence_trap.blend) · [파츠·피벗 카탈로그](essence_trap/v001/catalog.json) · [기존 덫과 소환·설치·발동 자세 비교](essence_trap/v001/previews/essence_trap_comparison.png)
- GLB의 기본 자세는 설치 완료 상태다. 바닥판은 기존 덫과 같은 0.90 × 0.75m이고, 접지면 중앙이 원점이다. 마법진은 바닥판 밖으로 조금 뻗는 시각 효과다. GLB는 +Y 위, +Z 정면이다.
- `pivot_left`와 `pivot_right` 아래에 턱·이빨·턱의 발광선이 각각 함께 달려 있다. 발동 자세는 두 부모 노드를 GLB +Z축 기준 +66°·−66° 돌린다. 소환과 발동의 키 포즈는 Blender 검토 장면에 있다. GLB에는 설치 자세의 메시와 피벗을 담았다.
- [정수 효과 렌더 `BuildCaveEssences`](../../SimpleGame/PrototypeEssence.cpp)가 설치 위치에 모델을 표시한다. 발동 시 덫 판정을 즉시 소모하고 닫힌 턱 자세를 0.48초 동안 따로 표시한다. 판정 반경은 [`Essence::TrapRadius`](../../SimpleGame/Essence.h)를 따른다.

## 원거리 장비와 전투 마법 v001

로우폴리 장비 8개, 기술 효과 11개, 플레이어 활 동작 1개와 활 아이콘을 제작했다. 사냥용 활·석궁·지팡이는 각 직업의 현재 코드 외형과 기존 로우폴리 장비를 참고해 게임용으로 디자인했다. 치수·색·시각 효과 타이밍은 프로젝트용 제작값이다.

- [카탈로그](ranged_and_magic/v001/catalog.json) · [Blender 원본](ranged_and_magic/v001/ranged_and_magic.blend) · [장비 미리보기](ranged_and_magic/v001/previews/equipment.png) · [마법 효과 미리보기](ranged_and_magic/v001/previews/magic_fx.png) · [활 동작 미리보기](ranged_and_magic/v001/previews/player_bow_motion.png)
- [사냥용 활 GLB](ranged_and_magic/v001/equipment/hunting_bow.glb) · [공용 화살 GLB](ranged_and_magic/v001/equipment/common_arrow.glb) · [플레이어 활 동작 GLB](ranged_and_magic/v001/animation/player_bow_motion.glb) · [사냥용 활 투명 PNG 아이콘](ranged_and_magic/v001/ui/gear_hunting_bow.png)
- 공통 규격은 미터 단위, GLB +Y 위·+Z 정면이다. 모든 메시 노드는 `애셋ID__파츠명`을 사용한다. 카탈로그의 `size_m_at_preview`는 X·Y·Z 순으로 대표 프레임의 외곽 크기를 기록한다. `.blend`의 `ASSET_LIBRARY`에서 분리된 원본을 편집하고 `REVIEW_*`에서 장착·대표 자세를 확인한다.

| 제작 대상 | 애셋과 조합 |
| --- | --- |
| 플레이어와 원거리 탐험가 | `hunting_bow`의 손잡이가 원점이다. 새 활의 세로 길이는 약 1.43m이며 기존 2.00m 도끼와 2.10m 플레이어를 축척 기준으로 삼았다. `common_arrow`는 전체 약 0.72m이며 오늬를 활의 `hunting_bow__anchor_nock`과 맞춘다. 같은 화살을 발사 연출에 사용한다. `explorer_quiver`는 어깨 장착점이 원점이며 장식용 화살을 숨길 수 있다. |
| 고블린 궁수 | 기존 `goblin_shortbow`, `goblin_quiver` 및 `DrawAndRelease`를 사용한다. 개별 발사 연출에서 `common_arrow`를 고블린 단궁 크기에 맞춰 사용한다. |
| 정찰병 | `scout_crossbow`에는 `anchor_grip`, `anchor_nock`, `anchor_rail_front`와 시위 동작 `AimReleaseReset`이 있다. `crossbow_bolt`는 길이 약 0.42m이며 꼬리 원점을 석궁 오늬와 맞춘다. |
| 마법사·신관 | `explorer_staff_base__anchor_head`에 `staff_arcane_head` 또는 `staff_divine_head`의 원점을 맞춘다. 수정과 후광 머리에 각각 `anchor_cast`가 있다. |
| 독화살·정령 화살·얼음창 | `poison_arrow_fx`는 공용 화살에 함께 씌운다. `spirit_arrow_fx`는 같은 오늬 원점에 쓰는 빛의 화살 외형이다. `ice_spear_fx`는 창날·결정 조각·냉기 꼬리를 따로 제어한다. 진행 방향은 모두 GLB +Z다. |
| 범위 공격과 신성 기술 | `blade_storm_fx`, `corrosion_fx`, `divine_heal_fx`, `divine_purify_fx`, `divine_ward_fx`, `divine_reinforce_fx`는 바닥 중심 원점이다. 보호막 전면은 GLB +Z를 향한다. 효과 메시의 `Pulse`는 키프레임으로 파츠를 움직이며 실제 표시 수명과 피해·회복 범위는 적용 단계에서 게임 이벤트를 따른다. |
| 소환과 정수 허상 | `ghoul_summon_fx`는 기존 구울이 나타나는 위치에 겹친다. `corrupted_gnome_decoy`는 기존 타락한 노움의 몸체 메시를 재사용하고 돌가루 파츠와 반복 `LureShimmer`를 추가했다. NPC 이능술사의 마법 덫에는 기존 `player_goblin_essence_trap`을 재사용할 수 있다. |

플레이어 활에는 `AimDrawRelease` 시위 클립과 기존 11개 뼈에 맞춘 `BowAimDrawRelease` 자세 클립이 있다. 두 클립은 30fps로 제작했으며 준비 1f, 조준 8f, 최대 당김 22f, 발사 27f, 회복 37f를 기준으로 맞춘다. 캐릭터 클립 GLB는 뼈대와 동작을 담고, Blender 검토 장면은 기존 플레이어 몸체를 함께 표시한다. 왼손 `forearm.L`은 활을 쥐고 오른손 `forearm.R`은 시위를 당긴다. 제작 자세의 조준축은 캐릭터 로컬 +Z에서 +X 쪽으로 약 46° 기울어 있으므로 장착 동작과 발사 방향을 연결할 때 이 오프셋을 사용한다.

적용할 때 [플레이어 장비 외형](../../SimpleGame/PrototypeWorld.cpp), [활 발사와 정수 효과](../../SimpleGame/PrototypeFieldEssence.cpp), [NPC 장착 모델](../../SimpleGame/PrototypeCavePopulation.cpp), [NPC 시전 효과](../../SimpleGame/PrototypeExplorerCombat.cpp)의 현재 위치·타이밍을 사용한다. 아이콘은 `GearId::Bow`에 대응한다. 반투명 효과에는 GLB 발광·알파 재질을 사용했으므로 게임 렌더러에서 해당 재질과 깊이 정렬을 대조한다.

런타임은 [변환 도구](../../Tools/Blender/prepare_ranged_models.py)로 카탈로그의 GLB를 검증해 전투 메시 21개, 활 아이콘, 활 발사·회복 자세를 `SimpleGame/Assets/Combat/v001`에 준비한다. 빌드는 실행 파일 옆의 같은 상대 경로에 복사한다. 플레이어 활은 기존 즉발 판정에 맞춰 발사부터 회복까지의 자세를 재생한다. NPC는 조준 시 당긴 시위 외형으로 바꾸며 마법 효과는 기존 적중 지점과 지속시간에 맞춰 나타난다. 소스와 변환본은 `prepare_ranged_models.py --check`로 대조할 수 있다.

## 라프도니아 1·6구역 외부 애셋 v001

[제작 요청서](RAFDONIA_DISTRICTS_1_AND_6_ASSET_BRIEF.md)에 따라 개별 GLB 140개와 표면·효과 PNG 9개를 제작했다. Blender 원본의 `ASSET_LIBRARY`에서 편집하며 `REVIEW_*` 장면에서 조립과 인체 축척을 확인한다. [Blender 원본](rafdonia_districts_1_6/v001/rafdonia_districts_1_6.blend) · [전체 카탈로그](rafdonia_districts_1_6/v001/catalog.json)

| 공간 | 제작·조립 범위 | 미리보기 |
| --- | --- | --- |
| 카르논 왕궁과 검문 | 첨탑 중앙 본체, 좌우 부속동, 모서리 탑, 기단, 정면 아치, 닫힌 문짝, 담장과 앞뜰. 원경에는 별도 간략 왕궁을 사용한다. 검문 초소·철문·울타리·안내판과 임시 문장의 배너를 조립한다. | [왕궁과 진입부](rafdonia_districts_1_6/v001/previews/01_carnon_palace.png) |
| 카르논 공공 대로 | 대저택 전면 2종과 안뜰 모듈, 상점 진열창·아케이드·차양, 공공 기관 주랑과 단차 모듈. 분수는 수반·중앙부·물줄기·수면 메시를 제공한다. `reuse_style_variants`에서 기존 건물의 카르논용 석재·지붕 재질을 지정한다. | [공공 대로와 광장](rafdonia_districts_1_6/v001/previews/02_carnon_boulevard.png) |
| 노움트리 농촌 | 경작지·작물 상태 3종·과수 열·목초지, 창고와 축사, 장터 소품, 목장 울타리, 소·양의 서기·풀 뜯기 자세. 풍차 날개는 +Z, 수차는 +X를 회전축으로 한다. 수차·목재 급수로·물 흐름을 별도 배치한다. | [농촌과 관개](rafdonia_districts_1_6/v001/previews/03_gnometree_irrigation.png) |
| 관개 수로와 교량 | 2.00m 폭 수로의 직선·굽이·갈림·끝과 각각의 수면을 대응시킨다. 예시 수면은 지면 아래 0.247m다. 목교의 통과 폭·상판 높이는 1.32m·0.31m, 석교는 3.40m·0.56m다. `module_recipes.bridges`에 상판·경사로·난간 배치값을 기록했다. | [교량과 통과 폭](rafdonia_districts_1_6/v001/previews/05_bridge_details.png) |
| 키아르비스 휴양지 | 저택 전면·출입 경계, 정원 돌문·교차길·테라스, 야외 온천과 휴게 시설, 승마장·마구간, 연못·잔교와 낚시 소품. 온천 수면과 투명 김 카드, 연못의 갈대·수초는 독립 애셋이다. | [정원·온천·승마장·낚시터](rafdonia_districts_1_6/v001/previews/04_kiarbis_resort.png) |
| 조립식 NPC | 카르논 경비·고급 상인, 노움트리 농부·목축 일꾼·방앗간 일꾼의 남녀 예시 10개. 신규 복장 파츠 8개는 이 패키지의 `101–108` 인덱스를 사용한다. 얼굴·몸체·투구와 기본 장비는 v003 인덱스와 출처를 따른다. | [남녀 NPC 조합](rafdonia_districts_1_6/v001/previews/06_npc_lineup.png) |

- GLB는 미터 단위이며 +Y 위·+Z 정면이다. 건물과 바닥의 원점은 지면 중앙, 문짝은 하단 경첩, 회전체는 축 중심을 사용한다. `anchors`, `walk_height_m`, `clearance_m`, `collision_reference`의 치수는 게임 배치와 충돌을 만드는 기준값이다. 교량은 카탈로그 조립 기준으로 실제 상판과 난간 사이를 대조했다.
- `reuse` 키는 기존 GLB 상대 경로를 가리킨다. 조립 예시에는 기존 건물·가로등·벤치·가판대·과수·말을 사용한다. 카탈로그의 `district_14_reuse`는 라비기온 14구역에서 사용할 주거·도로·공용 소품을 가리킨다.
- 왕궁과 귀족 저택은 외관과 닫힌 진입 경계를 제작했다. 카르논의 개방 공공 공간과 키아르비스 시설 배치는 요청서의 게임용 설정을 따르며 구체적인 건축 실루엣, 문장과 치수는 프로젝트 디자인이다. [소설 192화 번역](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/192)
- 게임에서는 네 조립 장면과 NPC 조합을 기존 보조 메시 팩으로 변환한다. 바닥과 물가의 텍스처는 삼각형 색에 굽고, 수면·김은 알파를 유지한다. 풍차·물레방아와 가축은 조립 장면에 지정된 자세로 배치한다. 재생성 및 검증은 `prepare_remaining_models.py`와 `--check`를 사용한다. [변환 도구](../../Tools/Blender/prepare_remaining_models.py)
- 합의한 공개 공간은 도보로 이동할 수 있다. 왕궁 안뜰의 검문선과 키아르비스 저택 문에는 충돌을 배치했다. 관개 수로에는 목교와 석교의 상판·경사로를 보행 높이에 연결했다. [구역 배치 코드](../../SimpleGame/PrototypeDistrictWorld.cpp)

## 라프도니아 5·7구역과 수정동굴 애셋

[제작 요청서](#기존-도형-교체용-3d-애셋-제작-요청서)에 맞춰 GLB 54개를 만들었다. 신규 모델은 53개이며 외곽 성벽 1개는 v003 몸체를 변형했다. 기존 GLB 23개는 카탈로그에서 원본 경로로 연결한다. NPC 3등신 몸체 파츠 6개는 Blender의 장착 검토용이다. 이 패키지는 제작본으로 보관한다.

- [Blender 편집 원본](remaining_lowpoly/v001/remaining_library.blend)에서 `ASSET_LIBRARY` 장면의 `ASSET_*` 컬렉션으로 개별 모델을 편집하고 `REVIEW_*` 장면으로 조합을 확인할 수 있다.
- [애셋 및 조합 카탈로그](remaining_lowpoly/v001/catalog.json)에 GLB 상대 경로, 실측 치수, 메시 이름, 피벗, 장착점과 조합 예시 31개를 기록했다. 신규·변형 파일은 `city/` 44개와 `cave/` 10개다.
- 개별 모델을 비교하려면 [도시 1](remaining_lowpoly/v001/previews/contact_city_1.png), [도시 2](remaining_lowpoly/v001/previews/contact_city_2.png), [도시 3](remaining_lowpoly/v001/previews/contact_city_3.png), [수정동굴](remaining_lowpoly/v001/previews/contact_cave.png), [재사용](remaining_lowpoly/v001/previews/contact_reuse.png) 비교판을 연다. 각 칸에 실측 치수를 표시했다.
- [웹툰 참고 개정 4종](remaining_lowpoly/v001/previews/11_webtoon_reference_assets.png)은 차원광장 포털, 2층 포털 표시, 바닥 마석, 정수의 확대 렌더다.

### 제작 범위와 조합

| 대상 | 카탈로그에서 찾을 모델 및 조합 | 조합 미리보기 |
| --- | --- | --- |
| 7구역 외곽 성벽 | `city_outer_wall` 몸체·상단 마감, `ref_CityWall` 원본, `wall_three_modules` 접합 예시 | [성벽 3구간](remaining_lowpoly/v001/previews/08_tile_seams.png) |
| 차원광장 | `city_dimension_gate` 바닥 소용돌이·광막·번개·입자, `city_portal_inlay` 원형 문양, `notice_party`, `notice_cave` | [차원광장](remaining_lowpoly/v001/previews/02_dimension_square.png) |
| 신전 정원 | `temple_garden_gate`, `temple_lantern_pillar`, `temple_inlay`, `temple_flowers_short`, `temple_flowers_long`, `temple_topiary_assembled`. 낮은 담, 생울타리, 봉헌석과 수반은 `ref_Wall4m`, `ref_Hedge`, `ref_OfferingStone`, `ref_Basin`을 재사용한다. | [돌문과 정원](remaining_lowpoly/v001/previews/03_temple_garden.png) |
| 마탑 앞마당 | `mage_forecourt_pillar`, `mage_forecourt_bench`. 마탑 벤치의 석재 다리와 목재 좌판을 따로 만들었다. | [도시 개별 모델 1](remaining_lowpoly/v001/previews/contact_city_1.png), [도시 개별 모델 2](remaining_lowpoly/v001/previews/contact_city_2.png) |
| 승강장 | `carriage_team_ordinary`, `carriage_team_noble`, `station_waiting`, `notice_fares`, `station_luggage_stack`. 말과 마구는 두 마차가 공유하고, 짐 더미는 기존 상자와 새 포대를 조합한다. | [마차와 말](remaining_lowpoly/v001/previews/01_station_teams.png), [승강장·거리 소품](remaining_lowpoly/v001/previews/04_street_fixtures.png) |
| 시장과 도매·물류 | `market_stall_assembled` 천막·가판대·사과·빵·허브, `market_bench_barrel`, `cargo_pallet_stack`, `ref_Handcart` | [시장·거리 소품](remaining_lowpoly/v001/previews/04_street_fixtures.png) |
| 길드·환전소·행정청·상점 | `notice_guild`, `notice_branch`, `guild_sign` 벽걸이 틀·표식, `exchange_awning`, `exchange_counter`, `civic_shelter_with_bench`, `shop_display_assembled` | [거리 소품](remaining_lowpoly/v001/previews/04_street_fixtures.png), [개별 모델 2](remaining_lowpoly/v001/previews/contact_city_2.png) |
| 공방과 주거 주변 | `workshop_assembly` 차양과 기존 `ref_Anvil`, `ref_Worktable`, `workshop_forge` 화덕과 불씨, `stacked_firewood`, `laundry_line` | [공방·거리 소품](remaining_lowpoly/v001/previews/04_street_fixtures.png) |
| 경비와 미궁 탐험가 | `guard_kit`은 v003 `NPC_UPPER_016_Guard`·`NPC_HEADWEAR_002_OpenHelm`과 전투 v001 `steel_spear` 조합이다. `explorer_kit`은 `steel_mace`를 오른손에 장착한다. | [NPC 장비 장착](remaining_lowpoly/v001/previews/07_npc_equipment.png) |
| 수정동굴 지형 소품 | `cave_obelisk`, `cave_crystal_cluster`, `cave_small_rock_1`~`3`, `cave_pool_assembled`, `cave_floor2_portal` | [기념비·수정·웅덩이·포탈](remaining_lowpoly/v001/previews/05_cave_landmarks.png) |
| 수정동굴 덫과 드롭 | `cave_goblin_trap`, `cave_trap_triggered`, `cave_magic_stone`, `cave_essence_wisp` | [덫 설치·발동과 드롭](remaining_lowpoly/v001/previews/06_cave_drops.png) |
| 반복 포장과 통로 | `city_road_repeat`, `city_sidewalk_repeat`, `city_crossing_paving`, `city_plaza_tile`, `cave_floor_repeat`, `cave_wall_repeat` | [도시 포장](remaining_lowpoly/v001/previews/09_surface_modules.png), [동굴 바닥·벽](remaining_lowpoly/v001/previews/10_cave_surfaces.png) |

### 좌표와 파츠 연결

- 1단위는 1m다. GLB는 +Y 위·+Z 정면, Blender는 +Z 위·−Y 정면이다. 카탈로그의 `dimensions_m`, `bounds_xyz_m`, `pivot_xyz_m`, `position_m`은 모두 GLB 축의 X·Y·Z 순서다. 치수는 기본 배치 상태에서 측정했다.
- 바닥형 애셋의 루트는 접지면 중앙이다. 벽·차양·간판·게시판 표면처럼 상대 위치에 배치하는 모델은 해당 카탈로그의 배치 또는 장착 정보를 사용한다. 마구는 말의 바닥 원점을 공유하며, 기존 무기는 원본 손 파지 피벗을 보존한다.
- 신규 GLB에는 애셋 ID를 이름으로 쓰는 루트와 `애셋ID__파츠명`, `애셋ID__anchor_장착점명`의 자식 노드가 있다. `parts[].node`로 개별 동작 대상을 고른다. 한 마차의 바퀴 네 개처럼 여러 노드가 같은 메시를 공유할 수 있다. `reused` 항목은 파일에서 `source_root_nodes`, `source_mesh_names`로 찾는다.
- `assembly_recipes[].instances`에는 `asset_id`, `translation_m`, `scale_xyz`, `yaw_deg`가 있다. 회전의 양수 방향은 +Y를 기준으로 +Z가 +X 쪽을 향한다. `state`가 지정된 덫은 동일한 루트에서 상태 회전을 적용한다. `review`가 이름에 붙은 조합과 Blender 검토 장면의 전체 배치는 외형 확인용이다. 실제 월드 위치는 제작 요청서에 연결된 배치 데이터를 따른다.
- 재질 기본색으로 나무, 석재, 철과 천을 구분했다. 포탈, 수면·잔물결, 수정 빛, 등불·화덕, 정수 꼬리는 `effect_role`이 있는 파츠를 따로 처리할 수 있다. 게시판의 표시선은 게임에서 안내문을 넣을 자리다.

### 치수와 상태 확인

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

### 포털·마석·정수의 웹툰 레퍼런스

공식 네이버웹툰 《게임 속 바바리안으로 살아남기》의 컷을 기준으로 로우폴리 외형을 개정했다. 회차와 컷의 위치는 카탈로그의 `visual_reference`에도 기록했다. Blender의 `REVIEW_REFERENCE_*` 장면에서 네 모델을 확대해 볼 수 있다.

| 모델 | 컷에서 확인한 특징과 3D 적용 | 공식 회차 |
| --- | --- | --- |
| [차원광장 포털](remaining_lowpoly/v001/previews/details/city_dimension_gate.png) | 입장 직전 보이는 원형 소용돌이, 분홍빛 보라색 번개와 세로 광선을 바닥·광막·번개 파츠로 만들었다. 효과의 폭과 높이는 프로젝트 배치에서 가져왔다. | [2화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=2) |
| [2층 포털 표시](remaining_lowpoly/v001/previews/details/cave_floor2_portal.png) | 비요른과 에르웬이 진입하는 컷의 청백색 빛, 물결과 입자를 반영했다. 빛에 가려진 외곽은 프로젝트의 세로 범위에 맞춰 불규칙한 에너지 경계로 설계했다. | [9화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=9) |
| [마석](remaining_lowpoly/v001/previews/details/cave_magic_stone.png) | 첫 고블린 처치 직후 바닥에 떨어진 붉은색·분홍색 마석의 납작한 윤곽과 기울어진 반사면을 반영했다. 폭은 이전 모델과 같은 0.72m다. | [3화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=3) |
| [정수](remaining_lowpoly/v001/previews/details/cave_essence_wisp.png) | 고블린 궁수의 정수가 보이는 컷의 흰 중심광, 푸른 불꽃과 둘레를 감싸며 올라가는 빛의 띠를 반영했다. | [11화 후반](https://comic.naver.com/webtoon/detail?titleId=808482&no=11) |

## 종족별 남녀 조립식 모델 v003

라프도니아 모델링 제작본. v001·v002는 보존했다. 일반 건물의 목재 널 지붕과 특수 건물 구분은 v002를 따른다. 게임 적용과 검증 경로는 인수인계 문서에 정리했다.

게임 코드 연결은 [조립식 NPC](#조립식-npc)와 [건물·자연·소품](#건물자연소품)을 참고한다.

### 인간·요정 확인

인간은 일반 귀, 요정은 길고 뾰족한 귀와 밝은 머리를 원작 컷과 대조했다. 인간 남성 WT_E037_I140·WT_E039_I100, 여성 WT_E057_I005·WT_E060_I041, 요정 여성 WT_E014_I155·WT_E014_I160, 요정 옆얼굴 WT_E036_I116을 비교 자료로 남겼다. 마지막 비교판에서 빠졌던 인간·요정을 `previews/human_elf_original_comparison.png`에 추가했다.

특정 인물의 머리색·복장은 선택형 예시다. 종족 전체의 고정 외형이나 직업 공통 제복으로 해석하지 않는다. 요정 남성 조형은 옆얼굴 컷의 귀·머리 특징을 참고한 미술적 각색이며, 해당 컷만으로 인물 신원·성별·전신 복장을 확정하지 않는다.

### 8개 외형 × 남녀

인간·바바리안·드워프·요정 및 적묘·흑곰·청랑·백토의 **16개 남녀 조합**을 만들었다. 얼굴·턱선과 옷의 허리·어깨·골반 변형을 함께 사용한다. 여성 바바리안도 종족의 넓은 체격을 유지한다. 드워프·흑곰 여성 예시는 수염 없는 별도 머리를 사용한다. 수염·머리·복장은 성별에 따른 착용 제한이 없다.

여성 드워프·흑곰·청랑, 남성 적묘 및 백토 남녀는 성별까지 확인되는 직접 컷을 확보한 디자인이 아니다. 해당 머리와 NPC 조합에 확인 한계를 별도 기록했다. 백토족은 종족 외형 자체가 임시안이다. 두 체형은 조립 예시이며, 원작의 모든 남녀 체형이 동일하다는 뜻이 아니다.

### 레고 구조 유지

완성 전신 메시를 종족×성별×직업마다 만들지 않는다. **87개 고유 NPC 파츠**를 슬롯별로 골라 조립한다. v002의 76개 파츠 번호와 슬롯 번호를 유지하고, 여성 머리 8개·머리카락 2개·천 안감 교차띠 상의 1개만 추가했다.

같은 상의·하의 메시 안에 `BodyFit_F` 변형 타깃 1개가 들어 있다. 남성 예시는 가중치 0, 여성 예시는 1을 쓴다. 별도 여성용 직업 의복 전체 세트를 복제하지 않는다. 다른 체형이나 머리·의복 조합도 선택할 수 있다. 원본 GLB의 기본 가중치는 0이며, 후속 작업에서 NPC 정보의 가중치를 적용해야 한다.

- 머리: 종족·외형별 독립 파츠. 기존 1~8 및 추가 9~16.
- 머리카락·상의·하의·손·신발·소품·머리장식·꼬리: 기존 슬롯 공유.
- `gender_index`: 남성 0, 여성 1.
- `body_fit_index`: M 0, F 1. 상의·하의의 `BodyFit_F` 가중치와 연결.
- `parts`: 슬롯별 안정 인덱스. 0은 미착용. GLB mesh 배열 순서를 인덱스로 사용하지 않는다.

요정 남녀 예시는 상의 21, 하의 1, 손 1, 신발 1을 공유한다. 머리만 4/12로 선택하고 같은 의복의 체형 가중치를 0/1로 바꾼다. 의복·직업은 성별로 제한하지 않는다. 투구 1·2를 쓰면 머리카락은 0으로 한다.

### 파일과 후속 구현

`rafdonia_model_library.blend`의 `NPC_RACE_GENDER_LINEUP`에서 16개 조합, `MODULAR_SHARED_PARTS`에서 공유 파츠를 확인한다. `MODEL_LIBRARY`에 발밑 원점의 편집 원본이 있다. 환경 검토 장면도 보존했다. `parts/*.glb`는 87개 개별 파츠, `npc_parts.glb`는 겹쳐 정렬된 원본 카탈로그다. 둘을 함께 불러 중복 생성하지 않는다.

`part_catalog.json`, `part_indices.csv`에 Object·Mesh 이름과 인덱스가 있다. `npc_examples.json`에는 기존 직업 조합을 남녀로 확장한 **88개 정보 예시**, 원작 특징 조합 8개, 종족별 남녀 검토 조합 16개를 넣었다. 게임 NPC의 실제 저장·생성·성별 시스템 구현은 하지 않았다. 검토 장면의 복제 메시는 배포 GLB에 포함하지 않는다.

모든 선택 파츠에 동일한 `scale_xyz`를 적용한다. Blender +Z 위/-Y 정면, GLB +Y 위/+Z 정면이므로 GLB 배율은 `[x,z,y]`다. 체형 변형은 공통 접합 영역을 고정한다. 게임은 여성 체형을 파츠 단위로 미리 구워 쓰고, 기존 이동·공격 자세에 맞춰 간단히 변형한다. 기존의 피부·의복 팔레트와 확인되지 않은 제복·신전·건축 부분의 한계는 [이전 검토 기록](#원작-이미지-레퍼런스-조사)을 따른다.

원작 이미지는 참고용이며 모델 텍스처에 포함하지 않았다. [컷별 출처](rafdonia_lowpoly/v003/gender_reference_review.json), [내보내기 검사](rafdonia_lowpoly/v003/validation_exports.json)를 함께 제공한다.

## 미궁 몬스터와 무기 모델 v001

미궁 1층의 몬스터 4종, 플레이어 장비 6종, 고블린 단검 1종을 만든 3D 로우폴리 모델링 묶음이다. 각 모델을 개별 GLB로 내보냈다. Blender 원본의 장면에서 몬스터와 무기를 같은 축척으로 비교할 수 있다.

게임 코드 연결은 [무기와 방패](#무기와-방패)와 [미궁 몬스터](#미궁-몬스터)를 참고한다.

| 장비 | 치수 | 조형 |
| --- | ---: | --- |
| 기존 장착 도끼 | 2.00m | 게임의 `axe.mesh`에서 가져온 비교 기준 |
| 강철 검 | 1.78m | 양날, 십자 가드, 가죽 파지부 |
| 강철 창 | 2.22m | 긴 목재 자루, 잎 모양 창날, 금속 소켓 |
| 강철 메이스 | 1.54m | 여섯 개의 날개형 타격면 |
| 강철 망치 | 1.66m | 양쪽이 넓은 사각 타격면과 금속 테두리 |
| 철 방패 | 0.80 × 1.00m | 어두운 철판, 황동색 리벳, 손잡이 |
| 강철 방패 | 0.85 × 1.02m | 밝은 보강 테두리, 중앙 돌출부, 손잡이 |
| 고블린 단검 | 0.58m | 고블린의 공격용 소품이며 별도 GLB도 제공 |

무기는 완성된 게임용 미터 축척으로 저장했다. 도끼 제작본에 쓰는 2.25배 확대를 새 무기에 다시 적용할 필요가 없다. 플레이어용 무기 파지부 굵기는 장착 도끼의 약 9cm를 기준으로 잡았다. 장비 지름·길이와 조형은 현재 [장비 아이콘](../../SimpleGame/Assets/UI/runtime)과 장착 도끼를 참고한 프로젝트 선택값이다.

| 몬스터 | 전체 높이 | 조형 |
| --- | ---: | --- |
| 고블린 | 1.30m | 녹색 소형 체형, 넓게 뻗은 귀, 가죽 장구류, 단검 |
| 노움 | 1.28m | 낮고 넓은 몸, 진흙과 돌의 색, 0.23m 암석형 머리 덮개 포함 |
| 구울 | 1.95m | 긴 팔과 손톱, 굽은 목, 헤진 천 |
| 칼날 늑대 | 1.65m | 네 발과 분리된 아래턱, 등 칼날을 포함한 높이 |

몬스터 크기는 [게임의 캐릭터 치수](../../SimpleGame/CharacterDimensions.h), 외형은 [프로젝트의 미궁 설정과 임시 실루엣](../../CRYSTAL_CAVE_IMPLEMENTATION.md)을 바탕으로 만들었다. 피부·얼굴·암석형 덮개 등 세부 조형은 이번 모델의 각색이다.

- [Blender 편집 원본](combat_lowpoly/v001/combat_library.blend), [GLB 카탈로그](combat_lowpoly/v001/catalog.json), [몬스터 렌더](combat_lowpoly/v001/previews/monsters.png), [탑다운 렌더](combat_lowpoly/v001/previews/monsters_overhead.png), [도끼 크기 비교판](combat_lowpoly/v001/previews/equipment_scale.png).
- 몬스터 원점은 발밑 중심이며 머리·팔다리·아래턱 등은 이름과 회전 기준점을 가진 개별 메시다. 장비 원점은 파지 중심이며 방패는 왼손 기준이다.
- Blender는 +Z 위·−Y 정면, GLB는 +Y 위·+Z 정면이다. 장비 길이 방향도 이 위쪽 축을 따른다.
- 카탈로그에 현재 장비·몬스터 ID, 메시 이름, 피벗, 미터 치수, 삼각형 수와 GLB 검사 결과를 기록했다. 몬스터는 모델당 약 2,000~2,800삼각형, 장비는 624~1,388삼각형이다.

제작본에는 정적 모델과 검토용 렌더가 들어 있다. 게임에서는 파츠 피벗으로 기존 공격 자세를 적용한다. 런타임 경로와 플레이 검증 항목은 [전투 v001 적용과 확인](#전투-v001-적용과-확인)에 정리했다.

## 게임 적용 및 검수

### 공통 가져오기 기준

- 1 단위는 1m다. Blender 좌표는 +Z 위, −Y 정면이고 GLB 좌표는 +Y 위, +Z 정면이다. Blender 벡터 `[x,y,z]`는 GLB에서 `[x,z,-y]`다. GLB 좌표나 노드 변환을 한 번 읽고 별도로 Blender 축 변환을 반복 적용하지 않는다.
- GLB의 노드와 메시 이름, 노드의 부모 기준 변환과 재질 색을 보존한다. 전투 몬스터는 파츠 메시 정점이 각 파츠 피벗 기준으로 저장돼 있다. 루트 아래 자식 노드의 이동값까지 적용해야 몸이 조립된다. 검토 카탈로그의 `pivot_blender_xyz_m`은 Blender 기준 참고값이다.
- 런타임에서 GLB를 바로 읽을지 기존 형식으로 미리 변환할지는 게임 쪽 구현에 맞춰 결정한다. 현재 도끼 로더는 `EQP1` 전용이라 GLB 파일을 복사하거나 확장자만 바꾸는 것으로 연결되지 않는다. 변환 방식을 택하면 현재 렌더러에서 면별 색을 보존할 수 있게 GLB의 PBR 기본색을 전달한다.
- 모델은 공유 캐시로 관리한다. 기존 코드 도형은 로드 실패 시 대체 외형으로 쓸 수 있다. 모델 파일은 `Assets/Modeling`의 제작본과 실행 파일 옆 런타임 배포본을 구분하고, 필요한 런타임 파일만 [프로젝트 복사 설정](../../SimpleGame/SimpleGame.vcxproj)에 연결한다.

### 플레이어 상세 3D 모델

- [`PreparePlayerModel`](../../SimpleGame/PrototypePlayerModel.cpp)이 [`player.mesh`](../../SimpleGame/Assets/Characters/player.mesh)의 `PLY2` 메시와 RGBA 텍스처를 읽는다. 본과 가중치 검사를 통과한 몸체를 기존 애니메이션에 연결하고, 파일이 없거나 호환되지 않으면 `BoxPlayerModel::Vertices()`로 대체한다. [플레이어 제작·런타임 기록](../../SimpleGame/Assets/Characters/README.md)에 포맷과 재생성 방법이 있다.
- `player.mesh`는 +Y 위·+Z 정면에 발이 원점인 **단위 키** 모델이다. 기존 플레이어 렌더에서 2.10m를 한 번 적용한다. 메시의 11개 본 테이블을 현재 `player.walk`, `player.run`, `player.attack`과 대조하고, 본 순서·가중치·UV를 보존한다.
- 기존 손 장착과 애니메이션을 이어 쓸 수 있는지 확인한다. 도끼 등 주무기는 오른손, 방패는 왼손이다. 몸 텍스처를 장착 무기 쪽에 공유하지 않도록 몸과 무기의 텍스처 경로를 확인한다. 메시 로드에 실패하면 기존 상자형 외형으로 표시한다.
- 대기, 걷기, 달리기, 좌·우 공격, 방패 착용, 피격·수면에서 발이 바닥에 닿고 무기가 손에 붙는지 확인한다. 플레이어 충돌, 공격 판정, 장비 크기는 기존 값을 유지한다.

### 무기와 방패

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

### 미궁 몬스터

| `CrystalCaveLayout::Monster` | 전투 모델 v001 파일 | 전체 높이 |
| --- | --- | ---: |
| `Goblin` (0) | `monsters/goblin.glb` | 1.30m |
| `Gnome` (1) | `monsters/gnome.glb` | 1.28m, 머리 덮개 포함 |
| `Ghoul` (2) | `monsters/ghoul.glb` | 1.95m |
| `BladeWolf` (3) | `monsters/blade_wolf.glb` | 1.65m, 등 칼날 포함 |

- 연결 지점은 [`BuildCaveMonsters`](../../SimpleGame/PrototypeCrystalCave.cpp)다. 위치·방향·조명·은폐·피격·사망 연출을 쓰는 기존 Actor에서 도형이 그려지는 부분을 교체한다. 분리 메시와 로컬 피벗은 제공되며 본, 피부 가중치, 애니메이션 클립은 없다. 기존 [`MonsterAttack::Sample`](../../SimpleGame/MonsterAttack.h)의 포즈를 연결할 때 몸통과 팔다리, 아래턱의 피벗으로 변형을 확인한다.
- 루트 원점은 지면 중앙이다. 노움의 몸 높이와 덮개, 늑대의 몸 높이와 등 칼날은 구분한다. 치수 근거는 [`CharacterDimensions.h`](../../SimpleGame/CharacterDimensions.h)다. 외형 높이를 기존 충돌이나 공격 범위로 자동 환산하지 않는다.
- 고블린 모델에 `MON_GOBLIN_HeldDagger`가 별도 노드로 들어 있다. 그 노드를 쓰거나 독립 단검 GLB를 손에 붙이는 방식 중 하나를 선택한다. 움직임을 붙일 때는 오른손 노드와 함께 따라가도록 한다.

#### 전투 v001 적용과 확인

- [변환 도구](../../Tools/Blender/prepare_combat_models.py)가 카탈로그의 GLB를 미터 축척의 CMV1 메시로 구운다. [런타임 매니페스트](../../SimpleGame/Assets/Combat/v001/manifest.json)에 소스 해시, 변환 결과 해시, 파츠 이름과 피벗이 들어 있다. `python Tools/Blender/prepare_combat_models.py --check`로 원본과 런타임 메시가 맞는지 읽기 전용으로 확인한다. 빌드에는 `SimpleGame/Assets/Combat/v001/*.mesh`만 복사한다.
- 살아 있는 몬스터는 화면에 보이는 개체만 종별로 모아 공유 GPU 메시를 그린다. 공격 자세와 걷기는 제작본 파츠 피벗을 사용한다. 고블린의 단검은 내장 노드를 오른팔에 연결했다. 죽는 동안의 반투명 처리와 먼지 샘플은 같은 모델을 기존 CPU 경로로 전달한다. 모델을 읽지 못하면 기존 도형을 사용한다.
- 새 빌드에서 `Tab`으로 검·창·메이스·망치와 철·강철 방패를 번갈아 착용해 손 위치와 크기를 확인한다. 방패는 메이스 또는 망치와 조합하거나 단독 착용할 수 있다. 미궁에서 `G`로 권역을 순회하며 고블린의 단검, 노움의 은폐와 횃불 노출, 구울의 팔 움직임, 칼날 늑대의 아래턱과 사망 먼지를 확인한다. 기존 공격 판정과 새 모델의 날 끝 위치에는 차이가 날 수 있다.
- 외형 적용 여부는 콘솔의 `[COMBAT MODEL] steel_sword.mesh draw=v001` 같은 행에서 확인할 수 있다. 각 모델을 실제 그리기 경로에 올릴 때 한 번만 표시한다. 기존 도형 경로는 `draw=procedural-fallback`으로 표시한다.

### 조립식 NPC

- NPC의 렌더 경로는 [도시 `DrawNpcs`](../../SimpleGame/PrototypeNpcs.cpp)와 [미궁 `DrawCaveExplorers`](../../SimpleGame/PrototypeCavePopulation.cpp)다. 기존 `appearance` 0~7과 `female` 값을 `appearance_index`와 `gender_index`에 대응시킨다. 직업과 외형을 분리하고 예시의 `npc_id`는 샘플 식별자로만 쓴다.
- `parts`의 번호는 슬롯 안의 안정 인덱스다. `(slot,index)`로 카탈로그를 조회하고 0은 미착용으로 해석한다. 투구 1·2는 머리카락 0을 쓴다. `npc_parts.glb`를 카탈로그로 사용할 때 개별 GLB와 중복 로드하지 않는다. 발밑 원점으로 정렬된 파츠를 겹쳐 조립하고 모든 파츠에 같은 `scale_xyz`를 적용한다. 배열은 Blender 기준이므로 GLB 배율은 `[x,z,y]`다. 기존 Actor의 키 보정과 같은 배율을 두 번 적용하지 않는다.
- 상의·하의의 `BodyFit_F` 모프는 예시에서 남성 0, 여성 1이다. GLB 기본 가중치는 0이므로 모프를 실행 시 처리하거나 필요한 두 형상을 미리 구워 변환한다. 피부·의복 팔레트 번호도 레시피에 따로 있다. 머리카락·모자·꼬리는 카탈로그 호환 조건을 따른다.

### 건물·자연·소품

- 환경의 연결 지점은 [`PrototypeBuildingLibrary`와 `BuildingPlacement`](../../SimpleGame/PrototypeBuildingLibrary.h)다. 환경 카탈로그의 키 또는 메시 이름에서 기존 건물 배치 키로 대응표를 만든다. 상점·주택 1개를 먼저 대조해 발밑 원점, 문 방향·폭, 바닥과 지붕 높이를 확인한다. 기존 건물 배치·보행·가림에 영향을 주는 충돌 경계를 함께 대조한 뒤 해당 모델의 나머지 인스턴스를 교체한다.
- 일반 건물에는 목재 널 지붕을 적용한다. [신전](../../SimpleGame/PrototypeTempleBlock.cpp)과 [마탑](../../SimpleGame/PrototypeMageTowerBlock.cpp)은 각 시설의 전용 석조 모델을 해당 블록에 연결한다. 완성 건물의 기존 지붕·간판·차양이 새 메시와 겹치지 않는지 확인하고, 문과 상호작용 위치를 유지한다.
- 자연물 14개는 `Rock01~03`, `GrassClump01~02`, `Shrub01~02`, 나무 5종, `CropPatch`, `Hedge`다. 도시 나무 생성은 [`PrototypeWorld::Tree`](../../SimpleGame/PrototypeWorld.cpp), 신전 정형수는 [신전 블록](../../SimpleGame/PrototypeTempleBlock.cpp), 미궁 장식 바위는 [`BuildCaveChunk`](../../SimpleGame/PrototypeCrystalCave.cpp)가 확인 지점이다. 실제 사용하는 장면의 배치 위치·높이·밀도를 따라 연결하고, 지형·미궁 통로와 자원이나 충돌 판정은 기존 값을 유지한다.
- 소품은 기존 배치와 동일한 발밑 기준으로 우물·벤치·상자·수레 등을 대응시킨다. `environment_library.glb` 또는 개별 GLB 중 하나를 사용하고, 새 배치가 필요한 자연물·소품은 기존 장면의 동선을 확인한다.

#### 플레이어·라프도니아 적용 확인

- [변환 도구](../../Tools/Blender/prepare_rafdonia_models.py)가 개별 GLB에서 환경 모델 46개와 NPC 파츠 87개를 읽고, 상의·하의는 여성 체형의 변형까지 구운다. [런타임 매니페스트](../../SimpleGame/Assets/Rafdonia/v003/manifest.json)에 원본과 변환 결과의 해시를 남긴다. `python Tools/Blender/prepare_rafdonia_models.py --check`로 다시 검증할 수 있다.
- 빌드는 `Assets/Rafdonia/v003/geometry.pack`을 실행 파일 옆에 복사한다. 파츠·환경 메시를 공유하고, 화면에 보이는 NPC의 조합과 자세를 캐시한다. 일반 건물, 신전, 마탑에는 완성된 외형을 쓰므로 별도의 지붕·문·창문 모듈을 한 번 더 얹지 않는다. 이동과 상호작용은 기존 장애물과 출입구를 기준으로 한다.
- 새 빌드에서 콘솔의 `[PLAYER] Loaded PLY2 body`와 `[RAFDONIA] Loaded v003 geometry`를 확인한다. 대기·걷기·달리기·공격에서 손과 발을 확인하고, 5·7구역의 상점·길드·여관·신전·마탑에서 문과 NPC의 상호작용 위치를 살핀다. 미궁에서는 탐험가의 이동·수면·사망 자세와 암석을 확인한다.

### 라프도니아·수정동굴 추가 v001

- [도시·수정동굴 제작본](#라프도니아-57구역과-수정동굴-애셋), 플레이어 정수 덫과 라프도니아 1·6구역을 [변환 도구](../../Tools/Blender/prepare_remaining_models.py)로 처리한다. GLB 177개에서 런타임 메시 173개와 반복 표면 팔레트 6개를 만든다. 고블린 덫과 플레이어 정수 덫은 각각 설치 자세와 발동 자세를 굽는다.
- [런타임 매니페스트](../../SimpleGame/Assets/Remaining/v001/manifest.json)에 소스와 팩 해시, 모델 키, 변환 방식이 있다. `python Tools/Blender/prepare_remaining_models.py --check`로 다시 대조한다. 빌드가 실행 파일 옆 `Assets/Remaining/v001/geometry.pack`에 팩을 복사한다.
- 7구역 차원광장·외곽 성벽과 마탑 앞, 두 구역의 신전·승강장 및 시장·공방·길드의 소품을 기존 위치에서 볼 수 있다. 차원광장 경비병은 v003 경비 복장과 전투 v001 창을 쓰고, 미궁 탐험가 메이스도 전투 v001을 재사용한다. 수정동굴에서는 기념비, 수정 군집, 웅덩이, 2층 포털, 고블린 덫, 마석·정수를 확인한다.
- 성벽·마차·시장 가판대의 불투명 모델은 공용 GPU 메시로 묶는다. 포털과 정수의 반투명 파츠는 기존 깊이 정렬 경로를 사용한다. 천막 천, 말과 바퀴는 현재 배치의 고정 자세다. 웅덩이는 기존 시드의 불규칙한 물가에 맞춰 변형한다.

### 미궁 애셋 v001 게임 적용과 확인

- [변환 도구](../../Tools/Blender/prepare_labyrinth_models.py)는 카탈로그와 SHA-256을 대조해 환경 GLB 20개를 하나의 `LBV1` 팩으로 묶고, 몬스터 17종의 강체 관절 동작을 `LMV1` 메시로 굽는다. 교체 장비 4개는 동작에 맞춰 장착된 GLB 메시를 사용한다. [런타임 매니페스트](../../SimpleGame/Assets/Labyrinth/v001/manifest.json)에 소스와 변환 결과 해시를 기록한다. `python Tools/Blender/prepare_labyrinth_models.py --check`로 검증할 수 있다.
- 게임은 기존 청크 바닥의 월드 X/Z에 20개 PNG 레이어를 투영한다. 1층은 젖은 암반, 석판과 잔돌을 기존 지형에 섞는다. 2층은 권역별 기본 표면·통행로·경계 마스크를 섞는다. 새 환경 소품은 기존 청크, 암벽, 랜드마크와 덫 위치를 이용한다. 숲의 별무리는 시야를 가리지 않도록 배경에 그린다.
- 2층 출현 지점은 기존 개체 ID로 기본 모델과 새 외형을 고르고, 리스폰 때 같은 외형을 사용한다. 모델별 `Idle`, `Move`, 공격 동작과 벽두더지 복귀 동작을 기존 행동에 연결했다. 예를 들어 고블린 궁수는 활과 발사 동작을 표시하며 실제 피해는 기존 고블린 판정을 사용한다. 종별 고유 AI, 원거리 투사체, 별도 등급·드롭은 게임 규칙 작업에서 다룰 항목이다.
- 벤시의 `Wail` 동작은 가까이서 시야가 닿을 때 울음 WAV를 재생한다. 빌드는 `Assets/Labyrinth/v001`에 런타임 팩과 메시, `textures`, `audio`를 복사한다. 누락된 팩이나 모델은 기존 외형으로 돌아가고, 바닥 PNG 묶음을 열지 못하면 기존 지면 색을 사용한다.
- 게임에서 1층 암흑지대·연못 가장자리의 바닥을 확인한 뒤, 2층 포털 네 곳으로 이동해 권역별 바닥·경계·소품과 몬스터 동작을 확인한다. 벤시 근처에서는 공격 동작에 맞춰 소리가 나는지 확인한다.

## 제작 기준과 레퍼런스 기록

제작 요청 당시의 치수와 라프도니아 v001·v002의 조사 기록이다. 포털·마석·정수의 현재 외형은 [웹툰 참고 개정 기록](#포털마석정수의-웹툰-레퍼런스)을 기준으로 확인한다.

### 기존 도형 교체용 3D 애셋 제작 요청서

라프도니아 5·7구역과 미궁 1층 수정동굴에서 지금도 코드로 만든 기본 도형을 쓰는 구조물, 소품, 장비의 제작 요청이다. 플레이 화면에서 눈에 띄는 **마차와 말, 차원 포탈, 신전 정원 돌문, 수정동굴 기념비**를 첫 시안 대상으로 권장한다. 위치와 크기는 현재 게임의 배치 코드를 기준으로 한다.

#### 제작 기준과 납품물

- 도시 애셋은 [라프도니아 v003](#종족별-남녀-조립식-모델-v003)의 로우폴리 실루엣과 색감에 맞춘다. 무기와 NPC 장비는 [전투 v001](#미궁-몬스터와-무기-모델-v001) 및 v003 NPC 파츠를 기준으로 크기와 재질을 맞춘다.
- 애셋별 GLB, 편집용 Blender 원본, 파일 경로가 담긴 카탈로그, 게임과 비슷한 사선 시점의 미리보기를 제공한다. 카탈로그에는 식별자, 파일 경로, 치수(m), 원점과 정면, 파츠 및 장착점 정보를 적는다. 파일 경로는 카탈로그 기준 상대 경로로 적는다.
- GLB는 1단위 1m, **+Y 위, +Z 정면**이다. 바닥 소품의 원점은 접지면 중앙, 손에 드는 장비의 원점은 파지점에 둔다. 기존 무기의 피벗은 [무기와 방패](#무기와-방패)를 참고한다.
- 기존 바닥 면적, 출입구 폭, 배치 방향과 높이를 기준으로 맞춘다. 충돌·이동 경로·상호작용 위치·전투 판정은 현재 게임 데이터가 담당한다. 기존 코드의 장애물 치수는 모델이 통행로로 튀어나오지 않는지 확인할 때 참고한다.
- 반복 구조물은 공유 가능한 모듈로 만들고, 움직이거나 상태가 바뀌는 부분은 파츠를 분리한다. 현재 변환 경로에 맞춰 주요 형태와 색을 메시 및 재질 기본색만으로도 읽을 수 있게 한다. 투명·발광·물 효과는 적용 단계에서 조정할 수 있도록 별도 메시나 재질로 분리한다.
- [환경 카탈로그](rafdonia_lowpoly/v003/environment_catalog.json)와 [전투 카탈로그](combat_lowpoly/v001/catalog.json)에 있는 모델은 먼저 재사용 가능 여부를 대조한다. 플레이어 몸체와 장비, 도시·미궁 NPC 몸체, 고블린·노움·구울·칼날늑대 몸체, 신전·마탑·길드 본체는 이미 연결돼 있다. 이번 목록의 NPC 작업은 장착물과 소지품이다.

#### 도시 구조물·소품

| 위치 | 제작 또는 재사용할 대상 | 외형·배치 참고 |
| --- | --- | --- |
| 7구역 외곽 성벽 | 반복 가능한 성벽 몸체와 상단 마감 | 기존 `CityWall`을 먼저 비교한다. 외곽 성벽은 곡선을 따라 여러 구간이 반복된다. 현재 구간은 약 18.2m 길이, 본체 4m 두께·30m 높이다. 이어 붙였을 때 틈이 생기지 않게 한다. [배치 코드](../../SimpleGame/PrototypeDistrictWorld.cpp#L60) |
| 7구역 12번 차원광장 | 도시 차원 포탈 석조 프레임, 포탈 표면, 바닥의 원형 석재 문양, 파티 모집·미궁 개방 게시판 | 현재 프레임은 상부 폭 8.4m, 높이 약 7m다. 발밑 광장을 평평하게 유지한다. 프레임과 빛나는 표면, 바닥 문양은 각각 교체할 수 있게 분리한다. 게시판은 공용 받침에 용도별 표면을 교체할 수 있다. [광장](../../SimpleGame/PrototypeRavigion.cpp#L13) · [포탈](../../SimpleGame/PrototypeCrystalCave.cpp#L52) |
| 5·7구역 16번 신전 | 정원 돌문, 앞마당 석조 등불 기둥, 바닥 장식, 화단·정형수의 석재 받침 | 돌문은 양쪽 기둥 위로 보가 걸친 형태다. 기존 기둥 중심 간격 4.4m, 보의 아래쪽 높이 3.6m를 기준으로 개구부를 맞춘다. 식생, 낮은 담장, 헌납석, 물받이는 v003 모델을 참고한다. [정원 구조물](../../SimpleGame/PrototypeTempleBlock.cpp#L134) · [화단](../../SimpleGame/PrototypeTempleBlock.cpp#L47) |
| 7구역 19번 마탑 | 앞마당의 돌기둥과 벤치 | 마탑 본체의 석재 톤을 따른다. 벤치는 `Bench` 재사용을 먼저 검토하고, 전용 변형이 필요하면 기존 석재 다리와 목재 좌판 구성을 참고한다. [배치 코드](../../SimpleGame/PrototypeMageTowerBlock.cpp#L23) |
| 5·7구역 18번 승강장 | 일반 마차, 귀족 마차, 말, 마구, 승강장 차양, 벤치, 요금 게시판, 짐 더미 | 일반 마차는 천막 지붕과 말 한 필, 귀족 마차는 단단한 지붕과 말 두 필이다. 차체·바퀴·말·마구를 분리하고 바퀴 축, 몰이꾼 좌석, 말 연결점이 드러나게 한다. 일반 마차는 이동 중에도 쓰인다. [마차와 말](../../SimpleGame/PrototypeStationBlock.cpp#L57) · [승강장 소품](../../SimpleGame/PrototypeStationBlock.cpp#L256) · [이동 마차](../../SimpleGame/PrototypeTransport.cpp#L163) |
| 5구역 12번 시장·19번 도매·물류 | 천막 노점과 진열 상품, 시장 벤치·통, 팔레트 위 상자 더미 | 천막, 가판대, 상품을 나눠 다른 조합으로 재사용할 수 있다. 벤치·통·상자는 `Bench`, `Barrel`, `Crate`를 우선 사용한다. 손수레는 `Handcart`가 적용돼 있다. [시장](../../SimpleGame/PrototypeMarketStudy.cpp#L118) · [도매·물류](../../SimpleGame/PrototypeLogisticsBlock.cpp) |
| 5·7구역 길드·환전소·행정생활 블록 | 길드 게시판과 벽걸이 간판, 환전 카운터·차양, 행정청 쉼터, 상점 앞 일부 진열대 | 게시판 받침, 벽걸이 간판 틀, 벤치처럼 공통인 부분은 공유한다. 표식은 교체할 수 있게 분리한다. 상점 진열대와 쉼터는 건물 출입구와 보행로를 기준으로 크기를 잡는다. [길드 본부](../../SimpleGame/PrototypeGuildBlock.cpp) · [일반 지부](../../SimpleGame/PrototypeBranchBlock.cpp#L73) · [환전소](../../SimpleGame/PrototypeExchangeBlock.cpp) · [행정청](../../SimpleGame/PrototypeServiceBlock.cpp#L144) · [상점 정면](../../SimpleGame/PrototypeShopfront.cpp) |
| 5·7구역 공방·주거 주변 | 대장간 야외 차양과 화덕, 장작 더미, 빨랫줄 | 모루와 작업대는 기존 `Anvil`, `Worktable`을 활용한다. 장작과 빨랫줄은 같은 모듈을 여러 블록에서 쓸 수 있도록 분리한다. [공방](../../SimpleGame/PrototypeWorkshopBlock.cpp#L115) · [장작·빨랫줄](../../SimpleGame/PrototypeInteriorProps.cpp#L57) |

#### NPC 장비

| 위치 | 작업 대상 | 기존 모델 및 장착 기준 |
| --- | --- | --- |
| 7구역 차원광장 경비병 | 가슴 장비, 투구, 창 | 경비병 몸체는 v003를 쓴다. 갑옷과 투구는 v003 의복·투구 파츠의 정렬을 따른다. 창은 전투 v001 `steel_spear`를 먼저 대조하고, 광장에서 세워 두는 배치에 맞춘다. [경비병 장비 배치](../../SimpleGame/PrototypeRavigion.cpp#L33) |
| 1층 미궁 탐험가 | 동행·적대·귀환 중에 드는 메이스 | 먼저 전투 v001 `steel_mace`를 적용 후보로 삼는다. v003 NPC 오른손 파지점에 맞추고 대기와 공격 자세에서 크기와 방향을 확인한다. 별도 외형이 필요할 경우 같은 파지 기준으로 제작한다. [탐험가 무기 렌더링](../../SimpleGame/PrototypeCavePopulation.cpp#L460) |

#### 미궁 1층 수정동굴

| 대상 | 제작·연출 방향 | 배치·상태 기준 |
| --- | --- | --- |
| 중앙 기념비 | 디플란 그라운델 가브릴리우스 기념비. 석조 받침과 위로 좁아지는 오벨리스크형 실루엣을 살린다. | 현재 하단 받침 지름 약 6m, 전체 높이 약 10.2m. [기념비](../../SimpleGame/PrototypeCrystalCave.cpp#L518) |
| 수정 군집과 작은 돌 | 큰 수정과 작은 수정이 섞인 군집, 벽 아래에 반복 배치할 작은 바위. | 수정은 암부에서도 실루엣을 읽을 수 있도록 하고 발광 부분을 분리한다. 기존 `Rock01`~`Rock03`은 큰 바위에 사용 중이므로 작은 돌에도 맞는지 먼저 확인한다. [수정과 자연물](../../SimpleGame/PrototypeCrystalCave.cpp#L403) |
| 지하 웅덩이 | 돌 가장자리와 수면 연출. | 실제 물 모양은 동굴의 가변 배치에 맞춘다. 가장자리 모듈은 반복 가능하게 하고 수면은 별도로 처리한다. [웅덩이](../../SimpleGame/PrototypeCrystalCave.cpp#L466) |
| 2층 포탈 표시 | 떠 있는 고리와 에너지 면. | 현재 형태는 상하 방향으로 긴 고리이며 바닥에 세워진 도시 차원 포탈과 용도가 다르다. 현재 떠 있는 높이와 통로 폭에 맞춘다. [포탈 표시](../../SimpleGame/PrototypeCrystalCave.cpp#L527) |
| 고블린 덫 | 바닥판, 양쪽 턱, 이빨. | 바닥판 기준 약 0.90 × 0.75m. 설치·발동 상태를 같은 원점으로 맞추고 턱은 분리한다. [덫](../../SimpleGame/PrototypeCrystalCave.cpp#L1541) |
| 바닥 마석과 정수 | 마석은 작은 결정형 드롭, 정수는 영혼처럼 떠 있는 코어와 위로 일렁이는 반투명 꼬리. | 마석과 정수의 실루엣은 작은 화면에서도 구분되게 한다. 정수는 현재의 상승 움직임을 이어 쓸 수 있도록 코어와 꼬리를 분리한다. [마석](../../SimpleGame/PrototypeCrystalCave.cpp#L1570) · [정수](../../SimpleGame/PrototypeEssence.cpp#L363) |

도시의 도로·인도·교차로·광장 포장과 동굴의 바닥·벽·통로도 현재 코드로 생성한다. 이 부분의 시안은 반복 포장 패턴, 이음새를 맞출 수 있는 벽·바닥 모듈이나 표면 재질 단위로 잡는다. 지형 전체를 고정 GLB 하나로 만들면 기존 길과 동굴의 생성 방식에 맞추기 어렵다. [도시 도로](../../SimpleGame/PrototypeDistrictWorld.cpp#L127) · [동굴 지형](../../SimpleGame/PrototypeCrystalCave.cpp)

### 1·2층 미궁 애셋 제작 목록

두 층의 바닥은 코드에서 만든 삼각형 지형 메시로 그린다. 1층은 `cave_floor_repeat`에서 추출한 색의 밝기를 삼각형마다 적용하고 일부 면에 석판과 균열 도형을 얹는다. 2층은 권역과 통행로에 따라 삼각형에 단색을 입힌다. 바닥 제작물은 기존 지형 메시 위에 반복해서 입힐 표면 텍스처다. [바닥 생성 코드](../../SimpleGame/PrototypeCrystalCave.cpp#L319) · [애셋 색 적용 코드](../../SimpleGame/PrototypeRafdoniaModels.cpp#L395)

#### 1층 수정동굴

| 대상 | 제작할 애셋 |
| --- | --- |
| 기본 바닥 | 이어 붙여도 경계가 드러나지 않는 짙은 청회색 암반 바닥 텍스처. 크기가 다른 자연 암편과 얇은 균열을 넣어 큰 삼각형 모서리처럼 보이는 무늬를 줄인다. |
| 부분 변형 | 바닥 바위에 파묻힌 깨진 석판, 잔돌이 모인 곳, 연못 가장자리의 젖은 암반. 기본 바닥과 이어지는 표면 변형이나 투명 배경의 작은 오버레이로 제공한다. |
| 바닥과 벽이 만나는 곳 | 기존 `cave_wall_repeat`와 톤을 맞춘 벽 밑동 암반과 작은 돌무더기. 통로 가장자리와 수정 군집의 받침 주변에서 재사용한다. |

기존 `cave_floor_repeat`와 `cave_wall_repeat` GLB는 돌의 형태와 색을 잡는 레퍼런스로 쓴다. 수정 군집, 작은 바위, 연못, 대현자의 기념비와 포털 모델도 재사용할 수 있다. 바닥에 수정광이나 횃불 빛을 구워 넣지 않는다. 수정 주변과 암흑지대의 밝기 차이는 게임 조명으로 표현한다. [기존 애셋과 미리보기](#라프도니아-57구역과-수정동굴-애셋)

#### 2층 권역별 제작 목록

| 권역 | 바닥 텍스처 | 지형·소품·몬스터 |
| --- | --- | --- |
| 북쪽 고블린 숲 | 낙엽이 깔린 흙과 뿌리 주변의 이끼. 포털 공터와 통행로에는 낙엽이 적은 다져진 흙. | 희미한 별무리 천장, 빽빽한 수관, 덤불, 덫의 낙엽 덮개. 고블린 검사의 굽은 칼과 궁수의 짧은 활·화살통. [소설 12화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/12) · [13화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/13) |
| 동쪽 짐승의 소굴 | 드러난 협곡 암반과 날카로운 자갈. 절벽 밑에는 돌부스러기, 좁은 길에는 밟혀 닳은 암반. | 높은 절벽의 직선·굽은 구간과 갈림길 부품, 굴 입구와 내부 바위. 거대칼날늑대, 벽두더지, 샤벨타이거, 웨어울프, 불카르. [소설 50화](https://www.pyg-kit.com/en/books/barbar-olarak-oyunda-hayatta-kalmak/chapters/18716) |
| 남쪽 망자의 땅 | 젖은 검은 진흙, 얕은 웅덩이 가장자리, 비교적 단단해진 검은 흙길. | 무너진 석조 벽과 잔해, 낮게 깔리는 안개. 스켈레톤, 벤시와 울음 효과음, 키메라 울프, 뼈와 살로 된 방패팔을 가진 데스핀드. [소설 110화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/110) |
| 서쪽 바위 사막 | 고운 모래, 자갈이 섞인 모래, 폐허 주변의 마른 암반. | 암봉, 무너진 석조 부품, 약한 지면 먼지. 타락한 노움, 코볼트와 방패병, 스톤골렘, 거석병, 샌드맨. [소설 89화](https://www.pyg-kit.com/en/books/barbar-olarak-oyunda-hayatta-kalmak/chapters/20833) · [101화](https://mexicanpharmonline.com/sct-novel/surviving-the-game-as-a-barbarian-2/chapter-101) |

포털, 덫, 마석과 정수, 고블린·칼날늑대·구울·노움 기본 모델은 재사용할 수 있다. 표의 바닥 표면 조합과 소품 구성은 소설의 지형 묘사를 바탕으로 잡은 게임 제작 기준이다.

#### 제작물 전달 기준

- 바닥마다 타일링되는 기본색 PNG와 실제 반복 크기(m)를 제공한다. 2층에서는 **권역 기본 바닥·통행로 표면·경계 표현에 쓸 텍스처**를 함께 준비한다. 기본색에는 구워 넣은 광원이나 그림자가 없어야 한다.
- 청크 경계와 2층의 권역 전환부에서 이음새가 보이지 않도록 서로 다른 표면을 나란히 놓은 미리보기를 제공한다. 기본 바닥과 통행로가 만나는 곳은 흙·자갈·낙엽이 섞이는 형태로 확인한다.
- 절벽 모서리·굴 입구·폐허 벽은 2층의 48m 청크에서 조합할 수 있도록 개별 GLB로 제공한다. 기본 골격을 공유할 수 있는 몬스터 변형은 장비·외형을 교체할 수 있게 하고, 벽두더지·벤시처럼 실루엣과 동작이 다른 종은 별도 모델과 동작을 준비한다.
- 파일 목록에 각 애셋 ID, 파일 경로, 적용 권역, 치수와 재사용 원본을 기록한다. 게임에 적용할 때 바닥 텍스처는 시각 표현에 쓰고 보행 높이와 충돌에는 기존 지형 데이터를 사용한다.

### 원작 이미지 대조 모델링 v002

2026-10-20. v001을 보존하고 새 경로에 만든 모델링 전용 수정본이다. 게임 소스·실행 애셋을 교체하지 않았으며 게임 빌드·적용·리그·애니메이션 작업은 하지 않았다.

#### 무엇을 보고 수정했는가

공식 WEBTOON 공개 회차 28개에서 후보 이미지 212장을 직접 이미지로 검토했고, 외형·의복·환경을 판별할 수 있는 **67개 컷**을 선별했다. 단순 검색 결과의 설명을 이미지 확인으로 대신하지 않았다. AI 생성 그림, 다른 작품, 미확인 팬아트는 근거에서 제외했다. [원작 컷별 출처·관찰 기록](#원작-이미지-레퍼런스-조사)과 `Assets/References/OriginalWebtoon/2026-10-20/curated_references.json`에 회차·원본 이미지 URL·보관 파일·관찰 특징을 남겼다.

원작의 성인 비율은 사용자가 지정한 약 3등신으로 단순화한다. 머리색·모자·목도리 등은 특정 인물에서 관찰한 선택형 변형이다. 해당 종족 전체가 반드시 그 색이나 복장을 사용한다는 뜻이 아니다.

| 수정 대상 | 적용한 조형 |
| --- | --- |
| 바바리안 | 드러난 근육, 교차 가죽띠, 어깨 보호구, 팔 문신, 짧은 머리와 땋은 머리 변형 |
| 드워프 | 넓은 얼굴, 긴 붉은 갈색 수염·땋은 가닥, 독립 금속 투구·갑옷 |
| 요정 | 길고 뾰족한 귀, 긴 밝은 머리, 망토·밝은 안쪽 옷·레이스업 의복 |
| 적묘족 | 붉은 물결 머리, 머리카락과 분리된 귀, 레이스업 가죽 겹옷, 독립 꼬리 |
| 흑곰족 | 검은 머리·수염, 둥근 귀, 금속·가죽 혼합 갑옷, 목도리 변형 |
| 청랑족 | 공개 147화에서 보이는 푸른 귀·갈기. 변신 체형을 평상시 몸통에 그대로 사용하지 않음 |
| 마법사 | 넓은 챙 모자, 겹옷·망토, 남색/금색 또는 붉은 분홍색 계열의 선택형 복장, 둥근 안경 |
| 일반 건물 | 밝은 상층 벽, 목조 골조와 대각 보강, 석재 기단. 사용자 지정 목재 널 지붕 유지 |
| 마탑 | 확인한 컷의 원통형 검은 외벽과 반복 맹아치. 전체 치수·상단 마감은 프로젝트 설계 |

#### 확인되지 않은 부분

- **백토족**: 직접 확인한 원작 외형 컷을 확보하지 못했다. 귀와 밝은 머리를 가진 임시 인간형 파츠이며 `provisional_no_direct_reference`로 표시한다. 종족 미리보기의 `*`도 이를 뜻한다.
- **신전**: 신뢰할 수 있는 웹툰 외관 컷을 확보하지 못했다. v001의 프로젝트 신전을 보존했고, 원작 외관 확인 완료로 표시하지 않았다.
- **직업 제복**: 현재 14개 직업 전부의 공식 공통 제복을 확정하지 않았다. 확인한 옷의 구조와 실용 소품을 응용한 파츠에는 `visual_style_adaptation_not_canonical_uniform` 등의 상태를 기록한다. 특정 인물·세력의 옷을 전체 직업의 제복으로 일반화하지 않는다.
- **건축 전체 형상·자연물**: 확인한 벽면·창·숲 형태를 참고한 로우폴리 각색이다. 개별 건물의 평면·높이·후면, 나무의 정확한 수종까지 원작에서 확인한 것은 아니다.

#### 파일

- `rafdonia_model_library.blend`: 파츠 원본과 종족·직업·원작 특징 조합·분해·환경 검토 장면.
- `npc_parts.glb`, `parts/*.glb`: 76개 독립 NPC 파츠의 라이브러리 및 개별 배포형.
- `environment_library.glb`, `environment/*.glb`: 46개 환경 모델의 라이브러리 및 개별 배포형.
- `part_catalog.json`, `part_indices.csv`: 안정 인덱스, 메시 이름, 참고 컷 ID, 확인 상태.
- `npc_examples.json`: 일반 조합 44개와 원작 특징을 대조하는 미술용 조합 8개. 실제 게임 NPC 생성·등록 데이터가 아니다.
- `previews/`: 실제 Blender 모델 렌더와 원작 컷 대조판.
- `validation_exports.json`, `validation_authoring.json`: 내보낸 파일과 모델링 범위 검사.

라이브러리 GLB는 모든 원본이 같은 원점에 정렬된 카탈로그다. 완성된 캐릭터나 배치된 도시로 가져오지 않는다. 전체 라이브러리와 개별 GLB 중 하나를 선택해 중복 로드하지 않는다. 원작 이미지는 참고 폴더에만 있으며 모델의 텍스처나 실행용 재료에 포함하지 않았다.

Blender Scene 목록에서 `REFERENCE_STUDIES`, `NPC_RACE_LINEUP`, `MODULAR_PARTS`, `NPC_JOBS`, `ENV_BUILDINGS`, `ENV_LANDMARKS`, `ENV_NATURE`를 전환한다. 상세 모델 검토 장면도 별도로 있다. `MODEL_LIBRARY`의 `AUTHORING_LIBRARY` 컬렉션에는 발밑 원점에 정렬된 편집 원본을 숨겨 두었다.

#### 파츠와 인덱스

v001의 슬롯 번호 0~6과 기존 파츠 번호를 유지했다. 같은 파츠의 외형을 수정했으며, 새로운 형상은 번호를 추가했다. 새 슬롯은 headwear=7, tail=8이다. 이름은 `NPC_HAIR_006_RedCatWaves`, `NPC_HEADWEAR_003_WideMageHat`, `NPC_TAIL_001_CatTail`처럼 슬롯·번호·설명으로 구분한다. Object와 Mesh datablock 이름은 같다.

| 슬롯 | 번호 | 파츠 수 |
| --- | ---: | ---: |
| head | 0 | 8 |
| hair | 1 | 10 |
| upper | 2 | 24 |
| lower | 3 | 5 |
| hands | 4 | 1 |
| feet | 5 | 4 |
| accessory | 6 | 18 |
| headwear | 7 | 5 |
| tail | 8 | 1 |

파츠 인덱스 0은 미착용이며, 슬롯 번호·종족 외형 번호·색상 번호의 0은 유효한 값이다. GLB mesh 배열의 순서를 안정 인덱스로 저장하지 않는다. `slot + part index`로 카탈로그의 object/mesh 이름을 찾는다. `reference_ids`는 선별 원작 이미지의 ID와 연결된다.

적묘족 탐험가 예: head=5, hair=6, upper=22, lower=1, hands=1, feet=1, accessory=1, headwear=0, tail=1. 몸통·복장과 머리·소품을 공유하므로 종족×직업×색상별 완성 전신을 추가 생성할 필요가 없다.

#### 접합·재질과 후속 작업

기본 파츠는 발밑 원점 (0,0,0), 높이 약 1.8m, 머리 단위 약 0.6m의 공통 좌표를 사용한다. 약 3등신은 신체 기준이며 귀 끝과 투구·모자의 높이는 부가된다. 모든 선택 파츠에 NPC 예시의 동일한 `scale_xyz`를 적용한다. Blender는 +Z 위/-Y 정면, GLB는 +Y 위/+Z 정면이므로 GLB 배율 순서는 [x,z,y]로 바꾼다.

투구 headwear 1·2는 hair=0과 조합한다. hair 6/7/8/9는 각각 적묘/흑곰/청랑/백토 머리에 맞춘 변형이다. 꼬리 1은 적묘족만 사용한다. 긴 옷 아래에는 lower=4와 신발을 사용한다. 기본 몸통은 upper에 포함되어 있으므로 별도 기본 몸통을 중복해서 넣지 않는다.

색상·피부 팔레트 번호는 저장 정보다. 엔진이 자동으로 적용하는 구현은 하지 않았다. `skin_palette_index`의 0은 따뜻한 피부, 1은 밝은 피부이며, 미리보기에서 머리·목·손을 함께 맞췄다. `MAT_skin_ref`와 관련 피부 재질을 같은 팔레트로 처리해야 한다. 머리·귀·수염·겹옷의 특징색 재질은 독립 이름을 사용하므로 후속 작업에서도 선택적으로 바꿀 수 있다.

모델은 평면 노멀, 외부 텍스처가 없는 단색 PBR 재질과 기본 UV0를 사용한다. 검토 장면의 색상 변형용 `REVIEW_ONLY_` 메시·텍스트·카메라·바닥·조명은 파츠 GLB에 내보내지 않았다. 리그·스키닝·변형 관절 검사·애니메이션·LOD·충돌·GPU 인스턴싱·실제 NPC에 외형 정보를 저장하는 기능은 후속 작업이다.

### 원작 이미지 레퍼런스 조사

공식 공개 웹툰 28개 회차의 후보 212장을 이미지로 검토하고, 외형·복장·배경을 읽을 수 있는 67개 컷을 선별했다. 후보 수는 유효 레퍼런스 수와 다르다. AI 생성 그림·타 작품·미확인 팬아트는 모델링 근거에서 제외했다.

이미지는 비공개 제작 참고용이다. 모델의 텍스처·게임 실행 애셋으로 사용하지 않는다. 원본 전체 회차를 재배포하는 자료가 아니다.

| ID | 관찰한 형태 | 공식 회차 |
| --- | --- | --- |
| WT_E001_I108 | 바바리안 가죽 샌들 | [공식 1화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-1/viewer?title_no=5515&episode_no=1) |
| WT_E001_I120 | 바바리안 얼굴·짧은 머리 | [공식 1화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-1/viewer?title_no=5515&episode_no=1) |
| WT_E001_I185 | 남녀 바바리안·머리 변형 | [공식 1화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-1/viewer?title_no=5515&episode_no=1) |
| WT_E012_I051 | 견갑·드러난 팔·문신 | [공식 12화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-12/viewer?title_no=5515&episode_no=12) |
| WT_E012_I052 | 모피 허리 장식·가죽띠 | [공식 12화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-12/viewer?title_no=5515&episode_no=12) |
| WT_E012_I053 | 요정 망토·머리·귀 | [공식 12화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-12/viewer?title_no=5515&episode_no=12) |
| WT_E012_I054 | 요정 여행복 색과 선 | [공식 12화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-12/viewer?title_no=5515&episode_no=12) |
| WT_E013_I112 | 바바리안 전신 실루엣 | [공식 13화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-13/viewer?title_no=5515&episode_no=13) |
| WT_E014_I014 | 바바리안 군중·공통 문신 | [공식 14화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-14/viewer?title_no=5515&episode_no=14) |
| WT_E014_I155 | 요정 망토·뾰족귀·긴 머리 | [공식 14화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-14/viewer?title_no=5515&episode_no=14) |
| WT_E014_I160 | 요정 얼굴 변형 | [공식 14화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-14/viewer?title_no=5515&episode_no=14) |
| WT_E015_I023 | 흰 블라우스·레이스업 겹옷 | [공식 15화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-15/viewer?title_no=5515&episode_no=15) |
| WT_E015_I115 | 여관 실내 목재·복장 | [공식 15화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-15/viewer?title_no=5515&episode_no=15) |
| WT_E018_I005 | 바바리안 등 문신 | [공식 18화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-18/viewer?title_no=5515&episode_no=18) |
| WT_E018_I020 | 장로 가죽·모피·금속 조합 | [공식 18화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-18/viewer?title_no=5515&episode_no=18) |
| WT_E018_I140 | 긴 금발·두 가닥 땋은 머리 | [공식 18화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-18/viewer?title_no=5515&episode_no=18) |
| WT_E023_I027 | 요정 귀·옆머리·눈색 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I062 | 두꺼운 어깨·팔 문신 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I063 | 드워프 긴 수염·체격 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I100 | 넓은 챙 모자·마법 겹옷 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I105 | 가죽 어깨 장식·근육 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I130 | 땋은 머리·어깨 보호구 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I132 | 마법사 모자·장식·옆선 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E023_I158 | 드워프 수염·금속 견갑 | [공식 23화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-23/viewer?title_no=5515&episode_no=23) |
| WT_E025_I027 | 챙 모자·금속 테두리 | [공식 25화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-25/viewer?title_no=5515&episode_no=25) |
| WT_E025_I133 | 탐험 배낭 | [공식 25화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-25/viewer?title_no=5515&episode_no=25) |
| WT_E037_I025 | 안경을 쓴 인간형 탐험가 | [공식 37화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-37/viewer?title_no=5515&episode_no=37) |
| WT_E037_I140 | 탐색꾼 목도리·배낭 | [공식 37화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-37/viewer?title_no=5515&episode_no=37) |
| WT_E037_I145 | 드워프 투구·갑옷·수염 | [공식 37화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-37/viewer?title_no=5515&episode_no=37) |
| WT_E037_I150 | 적묘족 얼굴·머리·가죽 겹옷 | [공식 37화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-37/viewer?title_no=5515&episode_no=37) |
| WT_E039_I062 | 금속 원형 방패 | [공식 39화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-39/viewer?title_no=5515&episode_no=39) |
| WT_E039_I098 | 적묘족 귀·물결 머리 | [공식 39화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-39/viewer?title_no=5515&episode_no=39) |
| WT_E039_I100 | 남색·금색 마법사 겹옷 | [공식 39화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-39/viewer?title_no=5515&episode_no=39) |
| WT_E039_I133 | 드워프 수염·투구 측면 | [공식 39화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-39/viewer?title_no=5515&episode_no=39) |
| WT_E057_I005 | 긴 머리 인간형 얼굴 | [공식 57화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-57-first-request/viewer?title_no=5515&episode_no=57) |
| WT_E057_I020 | 서류 업무 인물의 겹옷·소매 | [공식 57화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-57-first-request/viewer?title_no=5515&episode_no=57) |
| WT_E057_I089 | 탐험가 파티와 석조 통로 | [공식 57화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-57-first-request/viewer?title_no=5515&episode_no=57) |
| WT_E059_I012 | 목도리·판금 여행복 | [공식 59화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-59-blessing-of-lethe/viewer?title_no=5515&episode_no=59) |
| WT_E059_I064 | 바바리안 팔 문신·노출 상체 | [공식 59화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-59-blessing-of-lethe/viewer?title_no=5515&episode_no=59) |
| WT_E060_I041 | 인간형 긴 머리·소매 | [공식 60화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-60-a-wonderful-day/viewer?title_no=5515&episode_no=60) |
| WT_E061_I042 | 장부·책의 형태 | [공식 61화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-61-meeting-with-nobility/viewer?title_no=5515&episode_no=61) |
| WT_E061_I141 | 둥근 안경·남색 겹옷 | [공식 61화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-61-meeting-with-nobility/viewer?title_no=5515&episode_no=61) |
| WT_E062_I005 | 라프도니아 석조 거리 | [공식 62화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-62-dimensional-collapse/viewer?title_no=5515&episode_no=62) |
| WT_E062_I080 | 탐험 파티의 견갑·옷·가방 | [공식 62화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-62-dimensional-collapse/viewer?title_no=5515&episode_no=62) |
| WT_E062_I120 | 평상복과 긴 머리 변형 | [공식 62화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-62-dimensional-collapse/viewer?title_no=5515&episode_no=62) |
| WT_E067_I134 | 마법 집단의 겹옷·테두리 | [공식 67화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-67-evil-spirit-detector/viewer?title_no=5515&episode_no=67) |
| WT_E069_I065 | 겨울 숲·침엽수 실루엣 | [공식 69화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-69-mafia/viewer?title_no=5515&episode_no=69) |
| WT_E069_I090 | 흑곰족 갑옷·수염·목도리 | [공식 69화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-69-mafia/viewer?title_no=5515&episode_no=69) |
| WT_E069_I095 | 적묘족 꼬리·흑곰족 전신 | [공식 69화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-69-mafia/viewer?title_no=5515&episode_no=69) |
| WT_E069_I100 | 흑곰족 체형·장비 조합 | [공식 69화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-69-mafia/viewer?title_no=5515&episode_no=69) |
| WT_E069_I105 | 코받침·뺨가리개 투구 | [공식 69화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-69-mafia/viewer?title_no=5515&episode_no=69) |
| WT_E087_I057 | 적묘족 꼬리 움직임 형태 | [공식 87화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-87-karlstein/viewer?title_no=5515&episode_no=87) |
| WT_E087_I090 | 바바리안 어깨 문신 | [공식 87화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-87-karlstein/viewer?title_no=5515&episode_no=87) |
| WT_E087_I146 | 적묘족 귀·옆머리 | [공식 87화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-87-karlstein/viewer?title_no=5515&episode_no=87) |
| WT_E103_I173 | 검은 원통형 마탑·반복 아치 | [공식 103화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-103-king/viewer?title_no=5515&episode_no=103) |
| WT_E103_I175 | 문신·가죽 교차띠·근육 | [공식 103화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s2-ep-103-king/viewer?title_no=5515&episode_no=103) |
| WT_E128_I130 | 목재 창살·유리창 | [공식 128화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-128-behela-alliance/viewer?title_no=5515&episode_no=128) |
| WT_E128_I131 | 밝은 벽·목조 골조 | [공식 128화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-128-behela-alliance/viewer?title_no=5515&episode_no=128) |
| WT_E147_I013 | 금속 갑옷·등판 | [공식 147화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-147-acquaintance/viewer?title_no=5515&episode_no=147) |
| WT_E147_I085 | 어두운 숲·나무 실루엣 | [공식 147화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-147-acquaintance/viewer?title_no=5515&episode_no=147) |
| WT_E147_I100 | 청랑족 푸른 귀·갈기 | [공식 147화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-147-acquaintance/viewer?title_no=5515&episode_no=147) |
| WT_E147_I102 | 미궁 숲·풀 군락·석지 | [공식 147화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-147-acquaintance/viewer?title_no=5515&episode_no=147) |
| WT_E147_I103 | 후드와 넓은 소매 | [공식 147화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-147-acquaintance/viewer?title_no=5515&episode_no=147) |
| WT_E148_I014 | 청랑족 변신 형태: 기본형과 구분 | [공식 148화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-148-if-hell-exists/viewer?title_no=5515&episode_no=148) |
| WT_E148_I143 | 마법사의 겹친 검은 로브 | [공식 148화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/s3-ep-148-if-hell-exists/viewer?title_no=5515&episode_no=148) |
| WT_E003_I022 | 바바리안 허리천·맨다리·샌들 | [공식 3화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-3/viewer?title_no=5515&episode_no=3) |
| WT_E039_I095 | 코받침·뺨가리개 투구의 정면 구조 | [공식 39화](https://www.webtoons.com/en/fantasy/surviving-the-game-as-a-barbarian/episode-39/viewer?title_no=5515&episode_no=39) |

#### 확인하지 못한 부분

백토족의 직접적인 웹툰 외형, 신전의 확실한 외관, 모든 직업의 공통 제복은 이번 조사로 확정하지 않았다. 청랑족의 변신 모습은 평상시 체형의 근거로 일반화하지 않았다. 마탑은 보이는 원통형 외벽과 반복 아치만 근거로 삼고, 128m 높이와 상단 마감은 기존 게임 설계로 구분했다.

각 파츠의 `reference_ids`는 `curated_references.json`의 ID와 연결된다. 머리색·모자·목도리는 특정 인물에서 관찰한 선택형 변형이며 해당 종족 전원의 고정 외형으로 주장하지 않는다.

### 라프도니아 로우폴리 모델 라이브러리 v001

2026-10-20 제작. 모델링 전용 산출물이다. 게임 소스·기존 게임 애셋을 교체하거나 게임을 빌드하지 않았다. 모델은 정적 A자 자세이며 리그·스키닝·애니메이션·충돌·NPC 조합 로더는 후속 작업이다.

#### 확인할 파일

- `rafdonia_model_library.blend`: 편집 가능한 파츠 원본과 직업·종족·파츠 분해·건물·자연·소품 검토 장면. Blender의 Scene 목록에서 장면을 전환한다.
- `npc_parts.glb`, `parts/*.glb`: NPC 공통 파츠 라이브러리와 개별 파츠. 라이브러리에서는 모든 파츠가 같은 원점에 겹쳐 있다. 완성 캐릭터가 아니라 조합용 원본이다.
- `environment_library.glb`, `environment/*.glb`: 환경 라이브러리와 개별 모델. 라이브러리는 동일 원점의 카탈로그이므로 개별 모델을 선택해 사용한다.
- `part_catalog.json`, `part_indices.csv`: 슬롯·안정 인덱스·메시 이름·한글 이름·삼각형 수 매핑.
- `npc_examples.json`: NPC 샘플별 파츠 인덱스, 종족, 직업, 색상 인덱스, 전체 배율. 실제 게임 인물 ID와 별도의 미술 샘플 ID다.
- `environment_catalog.json`: 환경 메시 이름·종류·파일·치수·목재 지붕 적용 여부.
- `previews/*.png`: 실제 3D 모델을 렌더한 검토 이미지.
- [설정과 조형의 근거](#설정과-조형의-근거) · 사용자 지시·프로젝트 설정·원작 참고·이번 조형상 선택의 구분.
- `validation_authoring.json`, `validation_exports.json`: 모델/메타데이터와 내보낸 GLB 검사 기록.

전체 라이브러리 GLB와 개별 GLB는 같은 형상을 두 가지 형태로 제공한 것이다. 후속 적용에서는 한 배포 형태를 선택하고 둘을 중복 로드하지 않는다. Blender의 `AUTHORING_LIBRARY`에는 원점에 정렬된 편집 원본을 숨겨 두었으며, 원본을 편집하려면 해당 컬렉션과 객체의 숨김을 해제한다.

#### NPC 구성

현재 구현에 등장하는 인간·바바리안·드워프·요정·적묘·흑곰·청랑·백토의 8종 외형을 대상으로 한다. 세계관의 용인족은 현재 군중 외형 목록에 없으므로 이번 카탈로그에 임의 추가하지 않았다. 백랑족은 기존 사용자 결정에 따라 제외한다.

14개 직업과 기존 인간 전용 경비·마부·매표·환전 담당, 직업 미정 일반 행인 예시를 포함한다. 탐험가는 모든 외형, 대장장이는 드워프, 여관 운영자·요리사는 인간과 수인, 그 밖의 현재 전문직과 기존 서비스 담당은 인간을 사용한다. 일반 행인에서는 바바리안을 제외한다. 성별을 직업 제한으로 사용하지 않는다. 현재 머리와 의복은 공통 스타일이며 성별별 해부학 메시를 별도 제작한 것은 아니다.

| 슬롯 | 슬롯 번호 | 파츠 수 | 역할 |
| --- | ---: | ---: | --- |
| head | 0 | 8 | 종족 머리와 귀, 드워프 수염 |
| hair | 1 | 5 | 인간형 머리카락 변형 |
| upper | 2 | 19 | 몸통·팔·소매·목과 직업별 의복 |
| lower | 3 | 4 | 바지·누비·정강이 보호구·로브 안쪽 바지 |
| hands | 4 | 1 | 공통 손 한 쌍 |
| feet | 5 | 3 | 가죽·작업·금속 장화 한 쌍 |
| accessory | 6 | 18 | 배낭·도구·장부·방패 등 직업 식별 소품 |

`NPC_HEAD_005_RedCat`, `NPC_UPPER_002_Explorer`처럼 슬롯·번호·설명 순서로 이름을 붙인다. Object와 Mesh datablock 이름을 일치시켰다. GLB node extras와 Blender custom properties에도 슬롯과 번호를 기록한다. 손·신발은 좌우 한 쌍이 한 파츠다. 상의는 몸통과 양팔을 포함하므로 별도 기본 몸통 메시를 함께 넣지 않는다.

파츠 선택 시 `slot + index`로 카탈로그의 이름을 찾는다. **파츠 인덱스 0은 미착용**이다. 슬롯 번호 0, 종족 외형 번호 0, 색상 번호 0은 각각 유효한 값이다. GLB 내부 mesh 배열의 순번은 안정 ID가 아니므로 저장하지 않는다. 이후 버전에서도 기존 번호는 재사용하지 말고 신규 번호를 추가한다.

적묘족 탐험가 예: head=5, hair=0, upper=2, lower=1, hands=1, feet=1, accessory=1. 종족 머리와 공통 탐험가 복장을 조합하며, 다른 종족 탐험가도 동일한 의복·신발·배낭을 참조한다.

8종 머리를 전신 NPC의 모든 종족×직업×색상 조합으로 복제하지 않는다. 조합은 JSON 참조로 남기고, 기본 원본/GLB에는 파츠별 고유 형상만 보관한다. 같은 인간 탐험가의 헤어·바지·신발·소품·색상을 바꾼 4개 개체 예시도 포함한다. 검토 장면의 색상 미리보기용 데이터 복사본은 `REVIEW_ONLY_` 이름이며 파츠 GLB에 포함되지 않는다.

#### 접합과 좌표

기본 비율은 높이 약 1.8m / 머리 단위 0.6m의 약 3등신이다. 귀·머리카락의 윤곽과 실제 조형 때문에 미세한 높이 차이가 있다. 최종 종족 신장과 폭은 `npc_examples.json`의 `scale_xyz`로 정의한다. 현재 프로젝트의 1.8 / 2.1 / 1.4 / 1.8 / 1.75 / 2.0 / 1.85 / 1.75m 기준을 사용하며 원작 종족 평균 신장이라고 주장하지 않는다.

모든 NPC 파츠 원점은 발밑 (0,0,0)이다. 파츠 자체를 머리 위치로 다시 이동하지 말고 동일 원점에서 조합한다. 동일 NPC의 모든 파츠에 같은 배율을 적용해야 손목·목·허리·발목이 맞는다. 기본 접합 높이는 발목 0.19m, 허리 약 0.72m, 손목 약 0.85m, 목 약 1.22m다. 접합부에는 작은 겹침을 두었다. 움직이는 관절의 변형 검사는 리그 제작 이후 대상이다.

Blender는 +Z 위 / -Y 정면, GLB는 +Y 위 / +Z 정면이다. JSON의 배율은 Blender XYZ 순서다. GLB에서 직접 적용할 배율은 [x,z,y]로 바꾼다. 파츠 메시에는 배율이 미리 굽혀져 있지 않다.

수인 머리는 귀까지 한 파츠이고, 공통 인간형 헤어는 귀와 충돌할 수 있으므로 수인에는 hair=0을 사용한다. 긴 의복 아래에는 lower=4와 신발을 사용한다. 상의·하의·손은 중립 피부 재질을 공유하며 창백한 머리와 맞추려면 후속 구현에서 `MAT_skin`, `MAT_skin_light`의 피부 팔레트도 함께 처리해야 한다.

#### 재질과 환경

모델은 평면 노멀과 공통 PBR 단색 재질을 사용한다. 외부 텍스처 없이 GLB만으로 형태와 색을 확인할 수 있다. UV0는 단색용 기본 UV이며 정교한 텍스처 도색용 아틀라스나 라이트맵 UV가 아니다. NPC의 다중 재질은 외형 검토와 부위별 색상 변경을 위한 구성으로, 엔진의 드로콜 최적화는 후속 작업이다.

색상 예시 6종은 `MAT_cloth`, `MAT_cloth_alt`, `MAT_hair`를 대상으로 한다. 팔레트 번호만 저장해도 GLB가 자동으로 개체별 색을 바꾸는 것은 아니며 후속 구현에서 재질 오버라이드를 적용해야 한다. 미리보기에는 해당 색상을 실제 적용했다.

일반 건물은 회색 석재와 **입체 목재 널 지붕**을 사용한다. 일부 널은 햇빛에 바랜 갈색·잿빛 목재·탁한 이끼색으로 구분한다. 건물은 전후좌우와 지붕이 있는 입체 외관이고 실내는 없다. 점포·여관·공방·주택·행정·길드·물류·농가의 재사용 가능한 외형 예시이며 도시 전체를 새로 배치한 것은 아니다.

신전은 기존 24×24m 본체·19m 중앙 지붕 기준의 흰 석조 외관을 참고한 별도 모델링 시안이다. 기존 게임에서 승인된 본당 메시를 추출한 동일 복제품은 아니다. 마탑은 기존 프로젝트의 128m 높이·창문 없는 검은 첨탑 기준을 따른다. 이 치수들은 게임 설정이며 원작 실측이 아니다. 두 특수 건물에는 목재 지붕 교체를 적용하지 않았다.

자연 요소는 다면 바위, 실제 입체 풀 군락, 관목, 활엽수·침엽수·고사목·과수·정형수, 밭과 생울타리다. 나뭇잎은 입체 덩어리이며 빌보드나 알파 평면이 아니다. 나무와 밭의 배치 지역은 도시 내부 노움트리·정원·미궁 맥락을 따른다. 저주받은 성벽 밖을 건강한 농촌으로 바꾸는 설정은 추가하지 않는다. 바위 하부는 땅에 묻히도록 원점 아래로 조금 연장될 수 있다.

#### 후속 적용에 넘기는 범위

엔진 구현은 다른 작업에서 진행한다. 이 패키지는 메시 이름·파츠 인덱스·조합 예시·공통 접합 규약을 제공한다. 리그와 애니메이션, 개체 색상 처리, GPU 인스턴싱, 가림·충돌·LOD, 실제 NPC ID에 외형 정보를 저장하는 기능은 구현하지 않았다. 검토 장면은 배치 예시이므로 카메라·조명·텍스트·바닥을 게임 메시로 가져오지 않는다.

### 설정과 조형의 근거

사용자가 명시한 사항을 가장 먼저 적용한다. 나머지는 프로젝트의 최신 설정과 그 문서가 정리한 원작 참고 범위를 따른다. 원작에서 확인하지 못한 조형 선택을 공식 설정처럼 기록하지 않는다.

| 구분 | 이번 적용 |
| --- | --- |
| 사용자 명시 | NPC 로우폴리 약 3등신, 자연·건물도 입체 로우폴리, 레고식 파츠 재사용, 명확한 메시 이름, NPC별 파츠 인덱스 |
| 2026-10-20 사용자 보정 | 일반 건물은 중세 목재 지붕. 신전·마탑 등 특수 건물은 예외 |
| 최신 NPC 설정 | `NPC_OCCUPATION_DESIGN.md`, `NPC_IMPLEMENTATION_PLAN.md`, `SimpleGame/NpcSimulation.h`의 현재 종족 외형 8종, 직업 14종, 기존 서비스 담당과 신장·직업 제한 |
| 세계·분위기 | `GAME_DESIGN_DOCUMENT_DRAFT.txt`의 라프도니아 성채도시, 무거운 회색 석조, 낮은 채도, 노움트리의 녹지, 미궁 의존 사회 |
| 신전 | `TEMPLE_REFERENCE.md`의 흰 건물·상층 창문 참고, 기존 게임의 본당 크기와 중앙/측랑 덩어리 |
| 마탑 | `MAGE_TOWER_REFERENCE.md`의 창문 없는 검은 첨탑 참고, 기존 게임용 128m 팔각형 첨탑 |
| 이번 조형 선택 | 얼굴의 단순화, 귀와 수염의 저면수 윤곽, 의복 봉제선·포켓·앞치마·소품 크기, 일반 건물 외형별 치수, 목재 널의 배색 |

원작 공식 연재처: [네이버 시리즈](https://series.naver.com/novel/detail.series?productNo=6037518), [네이버 웹툰](https://comic.naver.com/webtoon/list?titleId=808482). 이번 작업에서 공식 작품 소개와 연재 페이지를 확인했다. 개별 유료 회차 전체와 웹툰 건축·종족 컷을 대조한 것은 아니다. 기존 문서에 인용된 비공식 번역과 팬 위키의 정보는 그 문서의 한계를 그대로 유지한다. 이번 조회에서 팬 위키 상세 페이지 접근은 실패하여 새로운 확정 근거로 사용하지 않았다.

특정 등장인물의 초상, 고유 장비, 특정 교단의 문장, 마법 학파의 문양을 임의로 복제하거나 확정하지 않는다. 직업별로 붙인 장부·도구·방패는 기능을 읽기 위한 일반적 시각 표식이다. 수인 귀의 자세한 길이·모양, 각 종족의 공식 얼굴 비율, 의복의 정확한 원작 고증이 완료됐다는 뜻은 아니다.

용인족은 세계관 문서에 존재하지만 현재 NPC 외형 카탈로그에는 없어서 제작 대상에 추가하지 않았다. 지역 명칭과 종족·직업 제한을 이번 모델링 작업에서 새로 변경하지 않았다. 14구역의 전용 건축·상징은 설정 미정이므로 추가하지 않았다.
