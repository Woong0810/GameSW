# 미궁 1·2층 로우폴리 애셋

[수정동굴 구현 문서의 제작 목록](../../../../CRYSTAL_CAVE_IMPLEMENTATION.md#12층-미궁-애셋-제작-목록)을 기준으로 제작했다. 지형·소품 20개, 움직이는 몬스터와 장비 변형 17개, 교체용 장비 4개를 개별 GLB로 제공한다. 바닥과 경계 텍스처는 PNG 20장이고, 벤시 울음은 WAV 1개다. 기존 파일 21개는 카탈로그의 상대 경로로 재사용한다.

- [Blender 편집 원본](labyrinth_library.blend) · `ASSET_LIBRARY`에 원본 컬렉션, `REVIEW_*`에 조합과 카메라가 있다.
- [전체 카탈로그](catalog.json) · 파일, 치수, 정면과 원점, 메시·부모 노드, 피벗, 장착점, 동작, 기존 원본 경로가 들어 있다.
- [바닥 타일](previews/01_floor_materials.png) · [권역 경계](previews/02_region_transitions.png) · [환경 모델 1](previews/09_props_1.png) · [환경 모델 2](previews/09_props_2.png)
- [몬스터 북·동](previews/10_monsters_1.png) · [몬스터 남·서](previews/10_monsters_2.png) · [교체 장비](previews/11_modular_equipment.png) · [벽두더지·벤시 키 포즈](previews/12_motion_studies.png) · [벤시 울음 WAV](audio/banshee_wail.wav)

## 납품 범위

| 권역 | 바닥 PNG | 환경, 몬스터, 장비 | 조합 |
| --- | --- | --- | --- |
| 1층 수정동굴 | 청회색 암반, 물가 젖은 암반, 깨진 석판·잔돌 투명 오버레이 | `f1_wall_foot`, `f1_wall_pebbles`. 기존 동굴 벽, 작은 바위, 수정 군집, 웅덩이, 기념비 재사용 | [바닥과 벽 접합](previews/03_crystal_floor.png) |
| 북 · 고블린 숲 | 낙엽 흙, 다져진 흙, 뿌리 이끼, 혼합 마스크 | 별무리 천장, 큰 나무, 수관 무리, 덤불, 덫 낙엽 덮개. 고블린 검사와 궁수, 굽은 칼·짧은 활·화살통 | [숲](previews/04_goblin_forest.png) · [별무리 천장 안쪽](previews/08_forest_star_ceiling.png) |
| 동 · 짐승의 소굴 | 협곡 암반, 밟혀 닳은 길, 너덜, 혼합 마스크 | 직선 절벽, 45° 절벽, T자 갈림길, 굴 입구와 내부 바위. 거대칼날늑대, 벽두더지, 샤벨타이거, 웨어울프, 불카르 | [협곡과 굴](previews/05_beast_lair.png) |
| 남 · 망자의 땅 | 검은 진흙, 다져진 검은 길, 얕은 물가, 혼합 마스크 | 무너진 벽과 석조 잔해, 얕은 물막, 지표 안개. 스켈레톤, 벤시와 울음, 키메라 울프, 데스핀드 | [폐허와 몬스터](previews/06_land_of_dead.png) |
| 서 · 바위 사막 | 고운 모래, 자갈 모랫길, 마른 암반, 혼합 마스크 | 암봉, 무너진 석벽, 부러진 기둥, 지면 먼지. 타락한 노움, 코볼트, 코볼트 방패병, 스톤골렘, 거석병, 샌드맨 | [사막과 몬스터](previews/07_rock_desert.png) |

## 원작 참고와 게임용 디자인

| 대상 | 자료에서 확인한 특징 | 참고한 장면과 회차 |
| --- | --- | --- |
| 수정동굴 | 어두운 청회색 바닥과 드러난 암반. 보이는 조명색은 기존 수정광이 담당한다. | [공식 웹툰 3화](https://comic.naver.com/webtoon/detail?titleId=808482&no=3) |
| 고블린 숲 | 별무리처럼 보이는 높고 어두운 천장, 수관과 흙길. 긴 귀와 마른 몸은 기존 고블린 모델에 이어 갔다. 검사의 칼날은 약 60cm, 궁수는 작고 하프처럼 보이는 활을 쓴다. | [공식 웹툰 10화](https://comic.naver.com/webtoon/detail?titleId=808482&no=10) · [11화](https://comic.naver.com/webtoon/detail?titleId=808482&no=11) · [소설 12화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/12) · [13화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/13) |
| 짐승의 소굴 | 좁은 길 양옆의 높은 절벽과 벼랑에 난 굴, 해당 권역의 몬스터 출현을 확인했다. | [소설 50화](https://www.pyg-kit.com/en/books/barbar-olarak-oyunda-hayatta-kalmak/chapters/18716) |
| 망자의 땅 | 검은 진흙과 석조 폐허, 앙상한 나무, 스켈레톤의 드러난 갈비뼈, 벤시의 울음. 데스핀드에는 붉은 눈, 검게 늘어진 옆머리, 어깨뿔과 한쪽 팔에 붙은 뼈·살 방패, 반대쪽의 굽은 칼날을 반영했다. | [공식 웹툰 19화](https://comic.naver.com/webtoon/detail?titleId=808482&no=19) · [20화](https://comic.naver.com/webtoon/detail?titleId=808482&no=20) · [소설 23화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/23) · [30화](https://asurascans.com/novels/surviving-the-game-as-a-barbarian/chapter/30) |
| 바위 사막 | 암석 사막과 타락한 노움·코볼트 계열·골렘·거석병·샌드맨의 출현을 확인했다. | [소설 89화](https://www.pyg-kit.com/en/books/barbar-olarak-oyunda-hayatta-kalmak/chapters/20833) |

원작 소설은 [네이버 시리즈 연재](https://series.naver.com/novel/detail.series?productNo=6037518)이며, 위 소설 링크는 문장 확인에 사용한 공개 번역본이다. 동·서쪽 일부 몬스터는 출현 기록과 종 특징까지 확인했다. 불카르의 등 돌기, 광물이 드러난 타락 노움, 두 석상 계열의 비율과 샌드맨의 모래층, 벤시의 청색 반투명 수의는 작은 화면에서 개체를 구분하기 위한 게임용 디자인이다. 수치·서쪽 배치·재질색은 제작 문서와 로우폴리 화면을 기준으로 정했다. 웹툰 컷과 원본 삽화는 납품물에 포함하지 않았다.

## 적용 기준

- GLB는 +Y 위·+Z 정면, 1단위 1m다. `dimensions_m`은 X·Y·Z 순이며 `local_pivot_m`과 장착점은 기록된 부모 노드를 기준으로 한다. `joint_*`를 통해 몸체와 장비가 함께 움직인다. 지면형은 접지면 중앙, 쥐는 장비는 파지점, 화살통은 등 장착점이다.
- 바닥의 색 PNG는 sRGB 512², 마스크는 선형 값, 1층 석판·잔돌은 RGBA다. 월드 X/Z를 각 `repeat_m`으로 나눠 샘플링하면 청크가 달라도 타일 위상이 유지된다. 마스크는 경계 전체를 대체하는 텍스처가 아니라 권역·통행로 가중치를 흔드는 스칼라 값으로 쓴다. 1층과 북·남 바닥의 주 반복 크기는 6m, 동·서 바닥은 8m, 1층 오버레이는 3m다. 바닥에 수정광, 횃불과 그림자를 굽지 않았다.
- 1층 벽 밑동의 연결점 간격은 6m다. 바닥의 작은 돌은 장식으로 반복할 수 있다. 2층 직선 절벽의 연결점 간격은 18m다. 굽은 절벽은 반경 15m, 45°이며 `join_left`·`join_right`를 이웃 방향에 맞춘다. T자 모델에는 3개 출구 기준점이 있다. 굴 입구는 폭 약 4.3m, 높이 약 4m의 시각 개구부와 앞·뒤 기준점을 갖는다.
- 덫의 낙엽은 기존 덫과 원점을 공유한다. 발동하면 덮개를 숨기거나 날리도록 `effect_role`을 적었다. 수면·안개·먼지는 알파 블렌딩이 필요한 개별 메시다. 별무리 천장은 배경이며 발광점이 지면 조명에 영향을 줄 필요는 없다.
- 장비를 바꿔 사용할 때 북쪽 고블린은 기존 몸체 메시를 공유한다. 타락한 노움은 기존 외형에 재질과 광물 파츠를 조합했고, 거대칼날늑대는 기존 늑대 파츠를 재사용했다. 독립 GLB에는 즉시 확인할 수 있도록 각각의 기본 장비와 동작을 포함했다. 검사·궁수와 방패병의 장비 GLB도 따로 있다.
- 몬스터 GLB는 이름 있는 강체 관절 노드를 애니메이션한다. `Idle`·`Move`와 종류별 전투 동작을 제공한다. 벽두더지는 `DigSurge`·`BurrowAndClimb`, 벤시는 `Wail`, 고블린 궁수는 `DrawAndRelease`, 데스핀드는 `ShieldSlash`를 사용한다. Blender에서는 해당 모델의 관련 NLA 트랙을 활성화해 수정할 수 있다. 벤시 `wail_origin`은 `Wail`에 연결할 48kHz 모노 효과음의 발원점이다.
- 이 패키지는 시각·음향 제작본이다. 기존 지형, 보행 높이와 충돌, 스폰·전투 판정, 폐쇄 시각은 런타임 데이터가 맡는다. 여기의 애니메이션과 음향 연결은 적용 작업에서 한다.
