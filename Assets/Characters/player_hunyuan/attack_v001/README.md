# 도끼 기본 공격 v001

2026-10-09. 기존 rig_v005의 11개 뼈·메시·UV·텍스처와 독립 200cm 도끼를 유지한다.
새 메시가 아닌 Blender Attack 액션을 제작하고 `player.attack`으로 베이크했다.
게임 빌드·실행은 수행하지 않았다.

## 동작과 연결

준비 0~0.28초 → 빠른 사선 베기/후속 동작 0.28~0.48초 → 회복 0.48~0.9초.
0.38초는 모션의 주요 키 시점이다. 피해 판정은 0.28~0.48초의 날 궤적을 사용한다.
몸통 방향 회전·무기 팔·팔꿈치·반대 팔을 함께 움직인다.
무기 팔의 Z축 회전으로 휘두르는 평면을 기울여, 무기를 든 쪽 위에서 반대쪽 아래로 벤다.
기존 리그는 별도 가슴 뼈가 없어 root 회전이 하체에도 전달되는 제한이 있다.
월드 이동은 없으며, 공격 중 이동·방향 변경·연속 입력은 차단한다.
도시에서는 Space로 모션·잔상만 확인하며 주민/시설에는 피해를 주지 않는다.
미궁에서는 날 궤적을 가로 방향으로 20% 확대한 면과 몬스터의 간단한 수직 캡슐 충돌 몸체를 비교한다.
잔상과 궤적 판정을 함께 확대하며, 도끼 모델 크기·베기 높이·모션 속도는 바꾸지 않는다.
따라서 잔상은 현재 도끼 메시보다 약간 더 멀리 닿는 게임용 공격 궤적이다.
추가로 베는 구간에 플레이어 전방 반원 2m 안의 몬스터는 잔상에 닿지 않아도 타격한다.
거리는 몬스터의 바닥 중심까지이며, 전방은 공격 시작 때 고정된 바라보는 방향을 기준으로 한다.
이 근거리 보정에도 벽 검사와 공격 ID를 적용한다. 준비·회복·오래된 잔상에는 보정 피해가 없다.
날 곡선의 7개 기준점과 공격 구간 48분할(240Hz)을 시작 때 캐시한다.
각 업데이트는 지난 시간부터 현재 시간까지 지나간 면만 검사한다. 긴 프레임에도 구간을 건너뛰지 않는다.
몬스터별 공격 ID로 같은 공격에서는 한 번만 피해를 주고, 새 공격은 다시 타격할 수 있다.
먼 몬스터는 구간 AABB로 먼저 제외한다. 잔상 표면과 충돌 검사가 같은 캐시·삼각형 분할을 사용한다.

기존 3m 바닥 부채꼴은 제거했다. 확대된 사선 궤적에 옅은 청백색 리본 잔상을 표시하고
0.14초 동안 사라지게 한다. HUD가 켜져 있으면 이번 업데이트의 판정 면은 빨간 윤곽으로 표시한다.
근거리 보정 반원은 타격 구간에만 바닥에 붉게 표시하며 벽에 막힌 부분은 잘라낸다.
오래된 잔상은 시각 효과만 남으며 피해를 주지 않는다. 판정에는 날 두께/오차를 위한 8cm 여유를 둔다.
몬스터 몸체와 이 여유는 근사 충돌이며 메시의 모든 삼각형을 검사하지 않는다.
미궁 벽에 막힌 날 기준점은 ClearSight로 자르고, 대상까지 시야도 새로 검사해 벽 너머 타격을 막는다.
벽에 부딪히는 별도 반동 모션이나 도끼 모델 자체의 벽 관통 방지는 이번 범위에 포함하지 않는다.
벽 모서리와 시간 샘플 사이의 기하학은 근사이며, 실제 게임에서 확인한다.
잔상은 깊이 검사·깊이 쓰기 OFF의 투명 배치 1회다. 최대 588면 중 최근 0.14초에 해당하는 면만 그린다.

몸과 독립 도끼는 같은 포즈 캐시를 공유하고, 도끼는 기존 forearm.L 소켓을 사용한다.
새 손가락 애니메이션이나 장비 크기·소켓 변경은 없다.
기존 걷기·달리기 파일은 변경하지 않는다. 일회성 샘플링은 클립 끝에서 멈추고 반복하지 않는다.
타이밍은 `SimpleGame/PlayerAttack.h`와 `Tools/Hunyuan3D/player_attack.json`을 맞춘다.

## 보존 파일과 재사용

임시 박스 몬스터에는 `SimpleGame/HitFeedback.h` 기준의 0.24초 시각 피격 반응을 적용한다.
상체 움찔에 더해 충돌 검사된 짧은 넉백과 0.045초 국소 히트스톱을 적용한다.
플레이어 공격 클립과 맞은 몬스터만 잠깐 정지하며, 전역 시간·다른 몬스터·UI·파편은 진행한다.
플레이어 정지는 공격 한 번에 한 번만 적용한다. 끝난 클립을 되감거나 공격 ID를 다시 쓰지 않는다.
몬스터는 정지 후 0.16초 동안 고블린 45cm/노움 30cm/구울 25cm/늑대 40cm까지 실제로 밀려난다.
5cm 이하 구간마다 기존 ClearWalk의 몸체 여유 반경으로 검사하며 벽에 닿으면 남은 힘을 버린다.
밀림 중 AI 이동은 억제한다. 공격 준비를 취소하는 별도 경직은 추가하지 않았다.
명중 섬광·6개 파편은 최대 32개 명중 풀에서 0.28초 동안 깊이 검사하며 표시한다.
효과 위치는 타격한 궤적 면 위의 근사점 또는 2m 보정 타격의 몸체 앞쪽이며 정밀 메시 접촉점은 아니다.
플레이어 피해는 20으로 복원했다. HP 60 몬스터는 세 번 타격하면 사망한다.
HP 0은 즉시 사망 처리하며, 모습만 마지막 피격 반응과 흰색 가루 연출 후 사라진다.
사망 렌더의 실제 박스 삼각형 표면에서 면적 비례로 48개 위치를 한 번 추출한다.
작은 순백색 가루는 수식 기반으로 떠오르며 0.85초 안에 사라진다. 주변 조명을 바꾸지는 않는다.
동시 사망 효과 최대 32개, 입자별 Actor·텍스처·물리 충돌 없음. G/R/재입장 때 초기화한다.
추가 검사: `Tools/Hunyuan3D/check_hit_feedback.py` (Python 참조 계산·소스 연결의 정적 검사).
넉백·히트스톱 검사: `Tools/Hunyuan3D/check_hit_response.py` (참조 시간·합성 충돌·정적 연결).
사망 가루 검사: `Tools/Hunyuan3D/check_death_dust.py` (참조 표면 샘플·수명·풀·정적 연결).

- `attack.blend`: 기존 rest 뼈대와 Attack 액션만 저장한 편집 라이브러리. 메시/텍스처 중복 없음.
- `review/attack_*.png`: 실제 게임 메시·클립·도끼 패키지로 만든 Blender 렌더. 게임 캡처는 아니다.
- `Tools/Hunyuan3D/author_player_attack.py`: 기존 리그에 설정 기반 액션을 만드는 재사용 도구.
- `Tools/Hunyuan3D/player_attack.json`: 타이밍과 주요 관절 회전 키. 단위는 초/라디안.
- `Tools/Hunyuan3D/export_player_animation.py`: Blender 액션 → PAN1 변환. Attack은 240Hz로 샘플링한다.
- `Tools/Hunyuan3D/check_player_attack.py`: 뼈 호환·일회성 재생·바닥 관통·관절/파지 검사.
- `Tools/Hunyuan3D/check_axe_sweep.py`: 기준점/메시 일치·기하 참조 계산·프레임 구간·중복 방지 연결 검사.
- `SimpleGame/Assets/Equipment/axe.blade`: 기존 도끼 날의 미터 단위 곡선 기준점.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Hunyuan3D/author_player_attack.py -- --source Assets/Characters/player_hunyuan/rig_v005/player.blend --output Assets/Characters/player_hunyuan/attack_v001/attack.blend
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Hunyuan3D/export_player_animation.py -- --source Assets/Characters/player_hunyuan/attack_v001/attack.blend --output SimpleGame/Assets/Characters/player.attack --clip Attack --sample-rate 240
& 'Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe' Tools/Hunyuan3D/check_player_attack.py
& 'Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe' Tools/Hunyuan3D/check_axe_sweep.py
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
참조 계산에서 30/60/144FPS와 1.5초 지연 프레임에도 공격 구간을 검사하고 대상당 한 번만 타격했다.
이는 Python 참조 계산 및 C++ 연결의 정적 검사이며 C++ 실행 검증은 아니다.
기존 걷기/달리기는 변경하지 않았다. 공격 클립은 새 드로우 호출·프레임별 디스크 읽기를 추가하지 않는다.
잔상 표시 때만 추가 배치 1회가 발생한다. 게임 안의 실제 표시는 사용자 빌드 후 확인한다.

사용자 빌드 후 도시에서 Space로 준비·휘두르기·회복과 손/도끼 연결을 확인한다.
미궁에서는 날이 스친 몬스터/스치지 않은 몬스터/벽 뒤 몬스터의 피해, 공격 중 WASD/Shift 입력,
G 순간이동·R 복귀·지도 열기/닫기와 공격 종료 후 이동 복귀를 확인한다.
