# 재사용 Blender 애셋 제작 도구

2026-10-08 정리: 초기 player_barbarian 실험 산출물은 제거했고 모든 제작
스크립트·프리셋과 독립 도끼 원본은 보존했다. 아래 버전별 설명은 제작 이력이며,
예시 명령으로 해당 출력 폴더를 다시 생성할 수 있다. 현재 게임 플레이어 원본은
`Assets/Characters/player_hunyuan/rig_v003`이다. 보존 경로는 `Assets/README.md` 참고.

Blender 5.1.2에서 생성·렌더·GLB 구조 검증한 초기 로우폴리/픽셀 텍스처 애셋이다.
스크립트는 일회용이 아니며 이 폴더에 보존한다. 게임 코드나 기존 프로토타입 모델은 변경하지 않는다.

## 파일 역할

- `asset_common.py`: 공통 메시 프리미티브, UV, 128×128 팔레트 텍스처, 확인용 조명.
- `humanoid_builder.py`: 인간형 체형·얼굴·기본 복장과 리그 생성. 무기를 생성하지 않는다.
- `presets/player_barbarian.json`: 체형, 키, 색상, 수염, 어깨 모피 설정. NPC 변형은 복사한 프리셋으로 시작한다.
- `build_player.py`: 인간형 생성 및 캐릭터 원본/GLB/미리보기 출력.
- `build_weapon.py`: 독립 도끼 생성. 다른 무기는 별도 빌더 함수와 설정으로 확장한다.
- `build_review_axe.py`, `presets/axe_review.json`: 곡선형 단날 도끼 v002 생성.
  미터 단위 치수, 파지 원점과 단일 재질을 유지한다. v001 생성기는 보존한다.
- `check_review_axe.py`: 신규 독립 도끼 GLB 구조·치수·UV·텍스처 검사.
- `compose_weapon_review.py`: 실제 Blender 렌더 4방향을 검토판으로 구성(Pillow 사용).
- `validate_assets.py`: GLB 분리 여부, 메시·재질 수, 장착 지점, 텍스처 필터 검증.

## 실행 (프로젝트 루트의 PowerShell)

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_player.py -- --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_weapon.py -- --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/validate_assets.py
```

이미 `.blend`가 있으면 중단한다. 기존 결과를 보존하려면 `--output Assets/Characters/player_barbarian/v002`처럼 새 버전을 지정한다. 의도적으로 재생성할 때만 `--overwrite`를 사용한다. Blender에서 직접 편집한 내용은 재생성 시 반영되지 않으므로 별도 버전에 저장한다.

인간형 변형: `--preset Tools/Blender/presets/custom.json --output Assets/Characters/custom/v001`.
도끼 크기: `--scale 0.95`. 무기는 캐릭터 체형과 독립적인 미터 단위다.

신규 도끼 v002는 `build_review_axe.py -- --render`로 만든다.
`presets/axe_review.json`으로 전체 길이·날 크기·두께·파지부·색상을 조절하고,
다음 시안은 `--output Assets/Equipment/axe/v003`처럼 새 경로에 보존한다.
상세 규약과 검사 명령은 `Assets/Equipment/axe/v002/README.md` 참고.
단독 미리보기는 약 88.889cm 원본의 실제 모델 렌더다. 현재 장착 프리셋은 2.25배 확대한다.
`export_equipment.py`가 GLB·장착 프리셋을 EQP1 패키지로 내보내고,
`review_equipped_player.py`가 실제 게임 패키지로 대기·걷기·달리기 장착 상태를 렌더한다.
장착 규약과 실행 방법은 `SimpleGame/Assets/Equipment/README.md` 참고.

## 산출물과 장착 규약

- `Assets/Characters/player_barbarian/v001`: 무기 없는 `player.blend`, `player.glb`, 텍스처, 정면·후면·사선 미리보기와 manifest.
- `Assets/Equipment/axe/v001`: 독립 `axe.blend`, `axe.glb`, 텍스처, 미리보기와 manifest.
- 캐릭터 원점은 발바닥. Blender +Z 위 / -Y 정면, GLB +Y 위 / +Z 정면.
- 도끼 원점은 손잡이의 파지점. Blender +Z 손잡이 방향 / +X 날 방향. GLB에서는 +Y 손잡이 방향 / +X 날 방향.
- `socket.hand.R`, `socket.hand.L`은 캐릭터 리그의 장착용 비변형 본이다. 장비는 해당 본의 월드 변환에 장비별 오프셋을 곱해 연결한다. 캐릭터 메시와 합치거나 캐릭터 크기에 맞춰 무조건 스케일링하지 않는다.
- Blender의 일반 bone-parent는 본 꼬리 기준 오프셋이 생길 수 있다. 연결 시 본 행렬/장비 원점을 기준으로 맞춰야 한다.
- 손은 단순화된 주먹이다. 무기 종류별 손잡이 정렬, 파지 포즈와 공격 애니메이션은 후속 작업이다.

## 현재 범위

### 다면 레퍼런스 반영 v006

`reference_body.py`와 `presets/player_reference.json`으로 맨발·손가락·붉은 허리천, 어깨에서 팔까지 이어지는 문신과 반대쪽 두 줄 띠를 추가한다. 기존 장비는 제거했다. 문신은 피부 폴리곤을 따라 생성하는 얇은 면이며 현재 텍스처가 아니다. 이미지 간 문신 좌우 표기가 일관되지 않아 정면 이미지에서 보는 왼쪽 배치를 우선했다(기존 리그 L 명칭 유지).

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_player.py -- --preset Tools/Blender/presets/player_reference.json --output Assets/Characters/player_barbarian/v006 --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/validate_assets.py -- v006
```

삼각형 6,680개, 메시 1개, 재질 1개, 본 18개. 원래 3천~5천 목표를 초과한 외형 시안이다. 문신을 텍스처로 옮기면 기하를 줄일 수 있다. 정면·측면·후면·사선 렌더와 `.blend`/`.glb`를 보존한다. 근육과 얼굴의 조형은 원본 일러스트보다 단순하며, 여러 부위가 독립된 분절형 메시이므로 완성된 변형용 토폴로지로 간주하지 않는다. 게임 미적용, 애니메이션 미포함.

### 게임 카메라 스타일 검증 v005

`warrior_refinement.py`는 몸통과 팔다리를 압축하고 머리 비율을 조정하며, 동일한 좌표 변환을 메시와 뼈대에 적용한다. 큰 가슴 돌출을 제거하고 머리카락을 옆으로 흐르는 덩어리로 수정했다. `style_review.py`는 4단계 명암과 외곽선을 비교하는 Blender 렌더 도구다. 이 스크립트들과 프리셋은 재사용을 위해 보존한다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_player.py -- --preset Tools/Blender/presets/player_style_review.json --output Assets/Characters/player_barbarian/v005 --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/validate_assets.py -- v005
```

- `reference_angle_4x.png`: 낮은 시점의 외형 검토용 4배 확대.
- `city_walk_native.png`, `city_walk_4x.png`: 도시 보행 시점의 원래 픽셀 크기와 최근접 4배 확대.
- `city_walk_no_outline_4x.png`: 동일 조건의 외곽선 없는 비교본.
- `city_high_native.png`, `city_high_4x.png`: 높은 보행 시점 비교.
- `city_detail_4x.png`: 동일 보행 각도에서 더 크게 렌더한 외형 확인용 이미지. 실제 기본 표시 크기와 다르다.
- `camera_review.json`: 투영 설정과 실제 렌더된 캐릭터 경계 크기.

1920×1080, 줌 10, 키 2m를 기준으로 `PrototypeScene.cpp`의 Scale/View와 `PrototypeDistrictWorld.cpp`의 DistrictWorldFocus를 재현한다. yaw 0.4rad, pitch 0.7rad/1.05rad이며 캐릭터가 카메라 쪽을 향하는 방향으로 검토한다. 측정 크기는 보행 39×56px, 높은 시점 39×42px(외곽선 제외)이다. 이것은 Blender에서 게임 투영 조건을 재현한 결과이며 실제 게임 스크린샷이 아니다.

모델은 3,534삼각형, 1메시·1재질, 18본이다. `.blend`에는 검토용 명암 셰이더가 적용되어 있고 `.glb`에는 일반 텍스처 재질을 내보낸다. 4단계 명암과 화면 외곽선은 게임 엔진에 아직 구현하지 않았다. 이 단계는 한 컷의 외형 검토이며 애니메이션, 게임 로딩 및 장비 교체 구현은 포함하지 않는다. 레퍼런스의 손으로 정리한 픽셀 묘사와는 차이가 남아 있다.

### 성인 전사 비율 v004

최신 게임 레퍼런스를 기준으로 `warrior_builder.py`에서 작은 머리, 넓은 어깨, 긴 다리의 성인 실루엣을 새로 구성했다. `profile()`은 단면 링을 연결하는 재사용 메시 도구다. 무기는 없으며 이전 버전은 보존한다. 기본 복장과 단일 본 가중치는 여전히 프로토타입이며 게임 미적용이다. 정면과 사선 렌더는 비율 확인용으로 픽셀 후처리를 하지 않는다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_player.py -- --preset Tools/Blender/presets/player_warrior.json --output Assets/Characters/player_barbarian/v004 --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/validate_assets.py -- v004
```

### 게임용 약 3등신 v003

`chibi_builder.py`와 `presets/player_chibi.json`은 큰 머리, 짧은 몸통·다리, 굵은 팔을 위한 독립 비율 생성기다. 기존 v001/v002 생성기를 덮어쓰지 않는다. 캐릭터는 2,380삼각형, 1메시·1재질, 18본이다. 무기와 애니메이션은 포함하지 않는다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_player.py -- --preset Tools/Blender/presets/player_chibi.json --output Assets/Characters/player_barbarian/v003 --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/validate_assets.py -- v003
```

비율 확인에는 `preview_front.png`와 `preview_three_quarter.png`를 사용한다. `preview_pixel.png`는 별도의 저해상도 실험 렌더이며 최종 픽셀 아트가 아니다. 현재 의복은 기본 외형에 포함되며 교체형 방어구와 엔진 연동은 후속 작업이다.

### 레퍼런스 반영 v002

`pixel_humanoid.py`는 기존 리그를 재사용하면서 근육 실루엣, 뾰족한 머리, 붉은 허리천, 모피 테두리와 문신을 만드는 스타일 확장이다. `presets/player_pixel.json`으로 선택한다. 무기는 포함하지 않으며 기존 v001 원본은 보존한다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/build_player.py -- --preset Tools/Blender/presets/player_pixel.json --output Assets/Characters/player_barbarian/v002 --render
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' --background --python-exit-code 1 --python Tools/Blender/validate_assets.py -- v002
```

v002는 4,084삼각형이다. `preview_pixel.png`는 160×192 Blender 렌더에 색 단계 제한과 1픽셀 외곽선을 적용하고 최근접 방식으로 4배 확대한 이미지다. 윤곽선과 색 단계 제한은 미리보기 후처리이며 GLB 재질 자체의 기능이 아니다. 동일한 게임 화면을 얻으려면 엔진에도 해당 렌더링 처리가 필요하다. 생성기는 v001과 v002를 모두 지원한다.

캐릭터 1메시·1재질·1,804삼각형, 변형 본 16개와 장착 본 2개. 관절은 단일 본 가중치의 분절형 방식이며 애니메이션은 아직 없다. 현재 기본 의복은 몸 메시에 포함되어 있다. 갑옷·투구·신발까지 교체하려면 의복 메시 분리와 몸통 숨김 규칙을 추가해야 한다.

128×128 최근접 필터 텍스처로 도트 질감을 준비했지만, 게임 화면의 최종 도트 크기와 저해상도 렌더링은 엔진에서 별도로 정해야 한다. 미리보기는 모델 형태 확인용 고해상도 렌더다. 게임 로딩·장착·애니메이션 기능은 이번 산출물에 포함하지 않는다.
