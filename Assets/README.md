# 유지할 제작 원본과 애셋

2026-10-08 미커밋 모델링 산출물을 정리했다. 재사용 제작 스크립트는
`Tools/Blender`, `Tools/TripoSR`, `Tools/Hunyuan3D`에 모두 보존한다.
로컬 모델 가중치와 Python 환경은 각 도구의 `.runtime`에 남겨두며 Git에서 제외한다.

현재 플레이어 제작 경로:

- `Characters/player_concept/multiview_v001`: 원본 정면·측면·후면 이미지.
- `Characters/player_hunyuan/multiview_v001`: 정렬된 입력 이미지와 최초 원형 메시.
- `Characters/player_hunyuan/multiview_v003`: 17,998삼각형으로 단순화한 메시와 설정 기록.
- `Characters/player_hunyuan/uv_rebuild_v012`: 최종 색상·UV·텍스처, 편집용 bake_source.blend, GLB, UV 검사 자료와 대표 미리보기.
- `Characters/player_hunyuan/rig_v005`: 현재 11개 뼈 리그와 걷기·달리기 원본. 기존 걷기 모양을 유지하고 달리기 다리 길이와 상체 기울기를 수정했다.
- `Characters/player_hunyuan/rig_v003`, `rig_v004`: 이전 걷기 원본과 비교용 달리기 버전.
- `Characters/player_hunyuan/attack_v001`: 기존 리그의 공격 액션 라이브러리와 실제 장착 렌더. 메시·텍스처는 복제하지 않는다.
- `../SimpleGame/Assets/Characters`: 게임이 읽는 `player.walk`, `player.run`, `player.attack`과 재연결할 상세 몸체 `player.mesh`. 현재 플레이어 외형은 코드에서 만든 상자형 몸을 사용한다.

상세 몸체, 도시·미궁 NPC, 건물·자연물의 게임 적용 기준은 [모델 적용 인수인계](Modeling/INTEGRATION.md)에 정리한다.

`Characters/player_sprite/v003`와 `Characters/player_triposr/references`는
재사용할 스타일·얼굴 참고 이미지로 남겼다. `Equipment/axe/v001`은 독립 무기 원본이다.
`Characters/player_sprite/v004`는 이전 픽셀 시안이다. 반복되는 앞발, 하체 반전,
얼굴 옆에 고정된 무기 팔 때문에 이동 애니메이션으로 승인되지 않았다.
`Characters/player_sprite/v005`는 문신·털 장식·가죽 의상 기준으로 다시 만든
한 방향 대기 4프레임/단일 이동 8프레임 시안과 포즈 가이드, 재생 미리보기다.
걷기·달리기를 구분하지 않는다. 도끼는 자세 검토를 위해 몸과 함께 그렸다.
게임 연결 및 장비 교체용 레이어 분리는 아직 하지 않았다.
`Characters/player_sprite/v006`은 새 참고 이미지 오른쪽의 작은 Front·Side·Back만
외형 기준으로 다시 만든 한 방향 시안이다. 짧은 바지·드러난 무릎과 단순한 얼굴을
반영하며 대기 4프레임/통합 이동 8프레임을 유지한다. 이전 버전과 게임 애셋은 보존한다.
비교 테스트 후 게임 연결은 제거했으며 게임은 기존 3D 플레이어만 사용한다.
스프라이트 원본·프레임 정보·미리보기·검사 스크립트는 비교 자료로 보존한다.
`Equipment/axe/v002`는 신규 참고 이미지 기반의 80cm 한손 도끼 시안이며,
편집 원본·GLB·실제 모델 렌더와 프리셋을 보존한다. 장착 프리셋에서 2.25배 확대하고
날을 정면으로 회전하여 `SimpleGame/Assets/Equipment/axe.mesh`로 게임에 연결했다.

사용하지 않는 초기 Blender/TripoSR 모델, Hunyuan 텍스처·UV 실험 버전,
이전 리그, 중복 미리보기, Blender 자동 백업과 Python 캐시는 제거했다.
각 도구 문서에 남은 옛 버전 예시는 제작 이력 또는 새로 생성할 출력 경로다.
기존 버전을 입력으로 지정하는 역사적 예시는 해당 입력을 다시 생성하거나
보존된 최종 경로로 바꿔야 한다. 원본 및 최종 애셋을 자동 정리 대상으로 취급하지 않는다.
