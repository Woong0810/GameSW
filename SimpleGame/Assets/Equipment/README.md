# 플레이어 장착 도끼

`axe.mesh`는 `Assets/Equipment/axe/v002/axe.glb`에서 내보낸 독립 강체 장비다.
원본은 약 88.889cm이며 장착용 프리셋에서 2.25배 확대한다.
현재 게임용 크기는 전체 길이 200cm, 날 높이 110.25cm, 머리 폭 94.5cm, 날 몸체 두께 약 4.10cm다.
전체 길이 200cm를 유지하고 날 높이·머리 폭을 30% 축소했다. 두께와 손잡이 굵기·파지점은 유지한다.
1,628삼각형, 128×128 색상 텍스처, 정적 GPU 버퍼, 장착 도끼 draw call 1회.

도끼는 강철 검·창과 비슷한 회청색 금속과 밝은 날, 목재·갈색 가죽 손잡이 팔레트를 사용한다. 색상 변경은 `axe.mesh`의 RGBA 텍스처에만 적용했다.

`Tools/Blender/presets/player_axe_socket.json`이 파지점·회전·장비 배율을 관리한다.
원본 소켓 데이터는 +X 손(리그 이름 `forearm.L`, 인덱스 6) 제작 기준이며,
원본 도끼의 +X 날 방향을 Y축 -90도 회전하여 캐릭터 정면 +Z로 맞추고,
X축 +55도 기울여 긴 자루를 팔뚝에서 앞으로 뺀다. 파지점은 손 중심
`(0.277, 0.353, 0.025)`로 맞춘다(단위 키 좌표). 기존 소켓보다 약 4.5cm 안쪽으로 보정했다.
실제 게임에서는 오른손 `forearm.R`(인덱스 8)에 장착한다. 원본 헤더의 본·피벗 호환성을 검사한 뒤
파지점 X를 반전한 `(-0.277, 0.353, 0.025)`를 사용한다. 메이스·망치도 같은 오른손을 사용하며,
방패는 왼손 `forearm.L`(인덱스 6)에 연결한다. 원본 제작 프리셋과 애셋 바이너리는 보존한다.
단위 키 좌표의 손 위치만 플레이어 키 2.10m를 곱한다. 무기 자체 크기에
플레이어 키를 다시 곱하지 않으며, SceneGraph Actor 배율은 몸과 무기에 함께 적용한다.

`Equipped axe` Actor는 Player의 자식으로 활성화·위치·회전·배율을 상속한다.
손의 세부 변환은 현재 Walk/Run 블렌드의 팔 본 행렬을 GPU에 전달한다.
도시/미궁의 기존 깊이 판정과 플레이어 밝기 tint를 사용한다.
파일 오류 시 경고 후 기존 단순 도끼를 사용하며, 정상 로드 시 기존 도끼는 그리지 않는다.
공격 전용 `player.attack`을 연결했다. 원본 왼손 공격 클립을 게임에서 오른손으로 대칭 리타겟해
몸과 도끼·잔상·충돌이 동일한 `forearm.R` 포즈를 공유한다. 몸 메시·문신은 반전하지 않는다.
좌클릭으로 주무기 제자리 공격, 우클릭으로 왼손 보조무기 공격을 재생한다. Space 공격은 제거했다.
손가락 파지 포즈는 아직 추가하지 않았다.

```powershell
& 'Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe' Tools/Blender/export_equipment.py --source Assets/Equipment/axe/v002/axe.glb --socket Tools/Blender/presets/player_axe_socket.json --blade-preset Tools/Blender/presets/axe_review.json --output SimpleGame/Assets/Equipment/axe.mesh
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --threads 4 --python-exit-code 1 --python Tools/Blender/review_equipped_player.py
```

EQP1 헤더는 64바이트: magic, 정점 수, 이미지 폭·높이, 본 인덱스,
부모 본 인덱스, rest pivot xyz, 단위 키 파지점 xyz, 회전 quaternion xyzw.
뒤에는 삼각형 정점당 float 9개(xyz/rgba/uv), RGBA8 이미지가 들어간다.
게임은 파일 크기·본 호환성·유한 수치·정규화된 회전을 확인한 뒤 한 번 로드한다.
빌드 시 프로젝트가 실행 파일 옆 `Assets/Equipment`로 복사한다.

`axe.blade`는 도끼 날 곡선의 7개 기준점이다(ABL1 텍스트, 미터 좌표).
`axe_profile.py`의 곡선을 모델 제작과 내보내기가 함께 사용하고 실제 메시와 일치하는지 검사한다.
렌더링과 궤적 계산은 같은 `EquipmentTransform`을 사용한다. 기준점 파일이 없거나
메시와 맞지 않으면 모션만으로 잘못된 타격을 만들지 않도록 공격을 비활성화한다.
파일은 `axe.mesh`와 함께 빌드 시 복사한다. 기존 메시·텍스처·소켓·크기는 변경하지 않았다.

`equipped_review`의 PNG는 실제 배포 패키지와 클립을 사용한 Blender 렌더다.
게임 스크린샷이 아니며 PBR 금속 반응은 현재 게임 셰이더에서 사용하지 않는다.
이번 검증은 패키지·애니메이션 데이터와 Blender 장착 렌더에 한정한다.
마우스 조준은 몸·장비·방패 전방과 공격 궤적에 함께 적용한다. 진행 중인 공격도 방향 변경을 허용한다.
몸·장비·날 기준점은 `PlayerCombatPose`의 상체 공격/하체 이동 합성 포즈를 함께 사용한다.
장비 종류와 이동 위상·블렌드·방향이 같으면 기본 궤적을 재사용하며, 달라지면 접지 높이를 반영해 다시 계산한다.
월드 위치·회전과 벽 검사를 갱신하되 공격 ID는 유지한다. 지난 잔상은 월드에 남고 이번 프레임 타격 샘플은 이동을 보간한다.
방향별 이동 자세는 몸·장비가 같은 캐시를 사용한다. 상세: 저장소 루트의 `PLAYER_MOUSE_MOVEMENT.md`.
게임 빌드와 실행은 사용자가 수행한다.
