# 플레이어 다중 시점 레퍼런스 v001

- 제작일: 2026-10-07
- 제작 방식: imagegen 스킬 / 내장 image_gen. 3D 생성은 실행하지 않음.
- 디자인 기준: `../compact_v002/concept.png` (기존 승인 디자인은 변경하지 않음).
- 검토 대상: `front.png`, `left.png`, `back.png`.
- `left-draft.png`: 몸통과 부츠에 사선 각도가 남은 초기 측면. 최종 입력에서 제외.
- 모든 시점은 독립 생성한 이미지이므로 정확한 기하학적 일치가 보장되는 렌더가 아님. 3D 변환 전 사용자 확인 및 필요시 정렬/배경 제거를 별도로 진행한다.

## 시점과 불변 요소

정면은 카메라를 바라보고, 왼쪽 측면은 화면 왼쪽을 바라본다. 후면은 얼굴이 보이지 않는다. 해부학적 왼팔에 문신과 어깨 털 장식, 오른팔에 두 개의 붉은 띠가 있다. 어깨끈은 왼쪽 어깨에서 오른쪽 허리로 이어진다. 후면의 의상은 정면 디자인을 이어서 추정한 것이며 원작의 확정된 후면 설정으로 취급하지 않는다.

## 생성 프롬프트 명세

공통: Use case: identity-preserve. Create one full-body orthographic reconstruction reference of exactly the approved barbarian, not a redesign. Preserve compact roughly three-head-tall proportions, large stern face, angled eyebrows, short chunky spiked brown hair, broad muscular torso, short powerful limbs, warm tan skin, simplified clothing and colors. Neutral standing stance, feet slightly apart, empty closed fists, arms slightly away from torso. Anatomical LEFT shoulder/arm has dark tribal spiral tattoo and cream fur shoulder pad; RIGHT upper arm has two red bands. Brown harness from LEFT shoulder to RIGHT hip, square silver chest buckle, brown forearm wraps with red bands and cream fur cuffs, round silver belt buckle, brown shorts with cream fur hem, red front cloth and side panels, chunky brown boots. Smooth simplified shading, gray background, neutral diffuse lighting, full hair and soles visible, no text, weapons, extra panels or new details.

- 정면 추가 지시: Exact straight front view, level shoulders and pelvis, no three-quarter angle, eyes and feet forward.
- 초기 측면 추가 지시: Strict LEFT SIDE PROFILE, character faces IMAGE LEFT, same unmoving stance, visible near shoulder is tattooed left shoulder, no separate head turn.
- 후면 추가 지시: Strict BACK VIEW, no face visible, tattoo and shoulder fur now IMAGE LEFT, red upper-arm bands IMAGE RIGHT. Single harness continues across back from LEFT shoulder to RIGHT hip. No front buckle on rear belt. Plain red rear cloth consistent with side panels. Heels visible, no front toes facing camera.
- 측면 교정 지시: Change ONLY camera angle of initial side reference to strict orthographic 90-degree LEFT profile, preserving identity/design and front-view height. Camera perpendicular to sagittal plane. Near/far legs project onto same silhouette, far boot nearly occluded. Show left boot outer side, toe left and heel right. Front belt buckle and chest harness buckle viewed edge-on, not broad front-facing shapes. No broad frontal torso surface; chest visible only in profile thickness. Prioritize technical side view over attractive three-quarter composition.

## 검토 결과

정면·왼쪽 측면·후면의 세 장을 입력 후보로 보관한다.
얼굴·의상·색상은 시각적으로 확인했다. 추론 모델에 대한 입력 시험은 아직 하지 않았다.
