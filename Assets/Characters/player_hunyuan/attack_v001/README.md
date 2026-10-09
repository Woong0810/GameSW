# 도끼 기본 공격 v001

2026-10-09. 기존 rig_v005의 11개 뼈·메시·UV·텍스처와 독립 200cm 도끼를 유지한다.
새 메시가 아닌 Blender Attack 액션을 제작하고 `player.attack`으로 베이크했다.
게임 빌드·실행은 수행하지 않았다.

## 동작과 연결

준비 0~0.28초 → 빠른 사선 베기/후속 동작 0.28~0.48초 → 회복 0.48~0.9초.
0.38초를 타격 시점으로 사용한다. 몸통 방향 회전·무기 팔·팔꿈치·반대 팔을 함께 움직인다.
무기 팔의 Z축 회전으로 휘두르는 평면을 기울여, 무기를 든 쪽 위에서 반대쪽 아래로 벤다.
기존 리그는 별도 가슴 뼈가 없어 root 회전이 하체에도 전달되는 제한이 있다.
월드 이동은 없으며, 공격 중 이동·방향 변경·연속 입력은 차단한다.
도시에서는 Space로 모션만 확인하고, 미궁에서는 기존 전방 3m/벽 검사로 한 번 타격한다.
현재 판정은 도끼 날의 연속 궤적 충돌 검사가 아닌 타격 이벤트 기반 범위 판정이다.

공격 중 바닥에 전방 3m 부채꼴 Hit 범위를 표시한다. 준비=노랑, 타격=빨강, 회복=옅은 파랑.
빨강은 확인하기 쉽도록 0.12초 유지하는 표시일 뿐이며, 피해는 0.38초에 한 번만 판정한다.
`PlayerAttack.h`의 Range/ForwardCosine을 판정과 표시가 함께 사용한다.
반각은 acos(0.35), 전체 각도 약 139도다. 미궁에서는 같은 ClearSight 조건으로 벽에 막힌
범위를 잘라 표시한다. 48분할 근사 도형이므로 벽 모서리와 곡선 경계의 픽셀까지 정확히 같지는 않다.
도시 범위는 모션 검토용이며 주민/시설에는 피해를 주지 않는다.
벽 검사는 공격 시작 때 캐시하고, 표시용 약 148삼각형은 한 번의 배치로 제출한다.

몸과 독립 도끼는 같은 포즈 캐시를 공유하고, 도끼는 기존 forearm.L 소켓을 사용한다.
새 손가락 애니메이션이나 장비 크기·소켓 변경은 없다.
기존 걷기·달리기 파일은 변경하지 않는다. 일회성 샘플링은 클립 끝에서 멈추고 반복하지 않는다.
타이밍은 `SimpleGame/PlayerAttack.h`와 `Tools/Hunyuan3D/player_attack.json`을 맞춘다.

## 보존 파일과 재사용

- `attack.blend`: 기존 rest 뼈대와 Attack 액션만 저장한 편집 라이브러리. 메시/텍스처 중복 없음.
- `review/attack_*.png`: 실제 게임 메시·클립·도끼 패키지로 만든 Blender 렌더. 게임 캡처는 아니다.
- `Tools/Hunyuan3D/author_player_attack.py`: 기존 리그에 설정 기반 액션을 만드는 재사용 도구.
- `Tools/Hunyuan3D/player_attack.json`: 타이밍과 주요 관절 회전 키. 단위는 초/라디안.
- `Tools/Hunyuan3D/export_player_animation.py`: Blender 액션 → PAN1 변환. Attack은 240Hz로 샘플링한다.
- `Tools/Hunyuan3D/check_player_attack.py`: 뼈 호환·일회성 재생·바닥 관통·관절/파지·타격 이벤트 검사.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Hunyuan3D/author_player_attack.py -- --source Assets/Characters/player_hunyuan/rig_v005/player.blend --output Assets/Characters/player_hunyuan/attack_v001/attack.blend
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Hunyuan3D/export_player_animation.py -- --source Assets/Characters/player_hunyuan/attack_v001/attack.blend --output SimpleGame/Assets/Characters/player.attack --clip Attack --sample-rate 240
& 'Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe' Tools/Hunyuan3D/check_player_attack.py
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Blender/review_equipped_player.py -- --attack --output Assets/Characters/player_hunyuan/attack_v001/review
```

이미 존재하는 출력은 제작 명령이 중단한다. 직접 편집한 액션은 내보내기만 수행한다.
설정 기반 재제작을 의도할 때만 제작 명령에 `--overwrite`를 추가한다.
PAN1의 cycle distance=1 필드는 형식 호환용이며 공격에 이동거리로 사용하지 않는다.

## 검사 결과와 게임 테스트

0.9초/217개 샘플/11개 뼈. 중간 샘플 보간을 포함한 관절 오차는 210cm 기준 약 2.1mm 이하.
검사 중 도끼의 바닥 관통을 찾아 후속 동작의 팔꿈치 각도를 조정했다.
사선 모션 검사에서 몸의 발바닥은 지면 위, 도끼 최저점은 지면에서 약 31cm 위다.
준비 끝에서 후속 동작까지 날 중심은 가로 약 64cm, 아래로 약 125cm 이동한다.
프레임이 타격 구간 전체를 건너뛰어도 타격 이벤트는 한 번 발생한다.
기존 걷기/달리기는 변경하지 않았다. 공격 클립은 새 드로우 호출·프레임별 디스크 읽기를 추가하지 않는다.
Hit 범위 표시 때만 추가 배치 1회가 발생한다. 게임 안의 실제 표시는 사용자 빌드 후 확인한다.

사용자 빌드 후 도시에서 Space로 준비·휘두르기·회복과 손/도끼 연결을 확인한다.
미궁에서는 전방 몬스터와 벽 뒤 몬스터의 피해, 공격 중 WASD/Shift 입력,
G 순간이동·R 복귀·지도 열기/닫기와 공격 종료 후 이동 복귀를 확인한다.
