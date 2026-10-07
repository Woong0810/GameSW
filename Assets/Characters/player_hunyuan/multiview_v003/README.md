# 단순화 형상 v003

원본 v001의 팔·부츠와 소매 주변 잔굴곡을 줄이고 어깨끈, 벨트, 의상 큰 형태를 유지했다. 머리 영역은 평활화에서 제외했다. v002는 과도한 평활화로 큰 형태까지 손실된 중간 시험이므로 사용하지 않는다.

최종 삼각형 18,000개(292,600개에서 약 93.8% 감소). 감축 후 발생한 작은 경계 구멍은 삼각형 두 개를 추가해 복구했고, watertight 및 면 방향 일관성 검사를 통과했다. `validation.json`은 최종 수치, `simplification.json`은 구멍 복구 전 수치다.

얼굴과 앞머리의 원본 생성 품질 문제는 아직 남아 있다. 이 단계는 형상 단순화만 수행했고, 후속 텍스처·리깅은 uv_rebuild_v012 및 rig_v003에 있다. `mesh.glb`는 재제작용 입력이며 중복 검토용 `review.blend`는 2026-10-08 정리에서 제거했다.

재사용 도구: Tools/Hunyuan3D/simplify_shape.py, repair_small_holes.py, render_shape.py.
