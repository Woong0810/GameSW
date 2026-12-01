# 한손 도끼 v002 — 모델 검토 단계

2026-10-08 제작. `concept_review.png`의 곡선형 단날 도끼를 참고하여
Blender 스크립트로 직접 구성했다. Hunyuan3D 변환 결과가 아니다.
기존 v001은 보존한다. 게임 장착용 패키지는 이 원본을 2.25배 확대하여
`SimpleGame/Assets/Equipment/axe.mesh`로 내보낸다. 현재 장착 크기는 200cm/날 110.25cm다.
날 방향은 장착 프리셋에서 캐릭터 정면으로 맞춘다.

강철 검·창 등과 색을 맞추기 위해 도끼 머리는 회청색 강철과 밝은 날, 자루와 손잡이는 따뜻한 목재와 갈색 가죽으로 조정했다. Blender 원본·GLB·게임용 텍스처에 같은 팔레트를 쓴다. 기존 장착 파일의 형상·파지점과 `axe.blade`는 그대로다. [다른 장비와의 비교 렌더](../../../Modeling/combat_lowpoly/v001/previews/equipment_scale.png)에서 확인할 수 있다.

## 크기와 구성

- 전체 길이 약 88.889cm, 날 높이 49cm, 도끼머리 전체 폭 42cm.
- 날 몸체 두께 18.2mm, 절삭 가장자리는 더 얇게 구성. 도끼머리 눈 부분은 두꺼운 별도 형상.
- 장착 전체 길이 200cm를 유지하고 날 높이·머리 폭을 30% 축소. 두께와 손잡이 굵기·파지점은 유지.
- 목재 자루, 가죽 파지부, 하단 금속 캡과 도끼머리 고정 칼라.
- 1,628삼각형, 원본 메시 정점 834개, 메시 1개·재질 1개. 뼈대와 애니메이션 없음.
- 폐쇄된 여러 부품을 한 메시로 합친 독립 강체 장비. 부품끼리 접하거나 일부 교차하며,
  하나의 연결된 조각으로 리토폴로지한 메시나 게임용 충돌 메시라는 뜻은 아니다.
- 단위는 미터. 원점은 가죽 손잡이 내부 파지 중심.
- Blender: 손잡이 +Z, 날 +X, 두께 Y. GLB: 손잡이 +Y, 날 +X, 두께 Z.

이 치수는 210cm 플레이어를 기준으로 제안한 시안이며 원작 확정 치수가 아니다.
손과의 정렬은 실제 런타임 패키지를 사용한 `equipped_review` 렌더로 확인한다.
공격 전용 궤적은 후속 작업이다.

## 파일

- `axe.blend`: 편집 원본과 검토용 카메라·조명. `EXPORT_Equipment`가 장비,
  `PREVIEW_ONLY`가 촬영용 오브젝트이며 후자는 GLB에 포함하지 않는다.
- `axe.glb`: 독립 강체 모델. 재질 텍스처를 내부에 포함.
- `axe_basecolor.png`, `axe_metalrough.png`: 128×128 공유 타일 팔레트.
  최근접 필터이며 축소 시 nearest mipmap을 사용한다.
  UV 타일 재사용은 의도된 방식이고 여러 레퍼런스를 겹쳐 투영하지 않았다.
- `preview_side.png`, `preview_front.png`, `preview_back.png`,
  `preview_three_quarter.png`: 실제 Blender 모델의 동일 조명 조건 렌더.
- `review_sheet.png`: 위 실제 렌더 4개를 나란히 배치한 검토판.
- `equipped_review/`: 초기 장착 각도와 손 위치를 검토한 기록. 색상은 위 최신 검토판을 기준으로 한다.
- `concept_review.png`: 앞서 생성한 디자인 참고 이미지. 실제 모델 렌더가 아니다.
- `manifest.json`: 치수·메시 검사 결과와 제작 원본 정보.

미리보기는 AgX·스튜디오 조명으로 렌더했다. 게임의 조명과 도트 후처리를
적용한 스크린샷이 아니므로 게임에서의 최종 색감/픽셀 크기와는 다르다.
참고 이미지의 미세한 표면 흠집은 그대로 복제하지 않고 형태를 우선 단순화했다.

## 재제작과 검사

프로젝트 루트에서 실행한다. 기존 파일은 기본적으로 덮어쓰지 않는다.
`--overwrite`는 스크립트로 생성한 결과를 의도적으로 다시 만들 때만 사용한다.
수작업 편집 원본은 보존하고 새 출력 버전을 지정한다.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --threads 4 --python-exit-code 1 --python Tools/Blender/build_review_axe.py -- --preset Tools/Blender/presets/axe_review.json --output Assets/Equipment/axe/v003 --render
& 'Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe' Tools/Blender/check_review_axe.py Assets/Equipment/axe/v003
& 'Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe' Tools/Blender/compose_weapon_review.py Assets/Equipment/axe/v003
```

프리셋의 길이·날 크기·두께·손잡이 크기·색상을 바꿔 재사용할 수 있다.
검사 스크립트는 GLB의 삼각형 수, 단일 메시/재질, 유한 좌표·법선·UV,
미터 치수, 원점, 내장 텍스처와 최근접 필터를 확인한다.
게임 빌드나 게임 실행은 수행하지 않았다.
