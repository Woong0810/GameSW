# v005 생성 기록

도구: 내장 image_gen, imagegen 스킬. 모든 출력은 투명 배경 요청.

사용자 디자인 이미지가 외형 기준이며 포즈 가이드는 관절/접지 궤적만 지정한다.
첫 두 시트는 앞발 반복이 남아 제외했다. 선택 시트는 포즈 가이드를 주 입력으로
삼아 각 프레임을 그린 버전이다. 생성 후 프레임 자체를 반전/보간하지 않는다.

## 이동 선택 시트 프롬프트

```text
Use case: stylized-concept.
Create a GAME SPRITE SHEET. Image1 is the PRIMARY authoritative skeleton POSE storyboard: exactly8 DIFFERENT poses, 4columns2rows. Image2 is ONLY the barbarian's clothing/face/proportions/style reference; do not copy its standing pose.
Trace the anatomical silhouette and joint locations of image1 frame by frame, then dress those bodies as image2's barbarian. The frame1 and frame5 leg silhouettes MUST be DIFFERENT as in the guide. The goal is a real animation sequence, not eight similar character portraits.
The ORANGE leg in the guide is the foreground leg and MUST cover the other leg when crossing. The BLUE leg is the background leg and MUST be covered by the foreground leg when crossing. Repaint orange/blue guide colors into matching leather boots and skin, but preserve their exact geometry and overlapping order.
Frame1 foreground thigh slopes FORWARD DOWN-RIGHT, foreground boot at front right; background thigh slopes BACK DOWN-LEFT, background boot at rear left.
Frame2 foreground foot planted ahead, background knee bent and foot lifted behind.
Frame3 foreground leg STRAIGHT DOWN supporting body, background leg BENT knee lifted.
Frame4 FOREGROUND THIGH NOW SLOPES BACK DOWN-LEFT, foreground boot at rear left; BACKGROUND THIGH SLOPES FORWARD DOWN-RIGHT, background boot ahead.
Frame5 FOREGROUND THIGH SLOPES BACK DOWN-LEFT with FOREGROUND BOOT AT LEFT REAR, BACKGROUND THIGH SLOPES FORWARD DOWN-RIGHT with BACKGROUND BOOT AT RIGHT FRONT. This is not a flipped character, only opposite limbs in the same facing direction. The front boot must appear BEHIND the near leg at the thigh overlap.
Frame6 same opposite-leg stride as5 but bent recovering foreground knee behind.
Frame7 BACKGROUND LEG STRAIGHT DOWN supporting body, FOREGROUND LEG BENT knee lifted passing in front.
Frame8 FOREGROUND thigh reaching forward down-right preparing frame1; BACKGROUND foot behind pushing on toe.
Each leg stays attached to its own hip. Draw eight genuinely different poses. The free arm moves according to the guide, opposite foreground leg. Match feet-ground line, body proportion and 3/4-facing screen-right camera in all8frames.
Character: 2.5head tall strong stocky tan barbarian with short spiky brown hair and stern small eyes, bare muscular chest, grey tribal tattoo covering visible shoulder and arm, diagonal brown harness silver buckle, red armband, fur wrist/waist/boot trim, brown shorts/boots, red loincloth. Simplified confident pixel clusters, dark outline, consistent pixel grid, pixel game sprite not smooth painting.
One purple-grey single-bladed axe, held in the far hand LOW beside WAIST with relaxed bent elbow. Axe head is ABOVE hand outside shoulder at screen-right, wooden shaft diagonal, bottom clear of floor. Never a fist beside face. Follow the stable low-carrying axe silhouette in the guide.
Exactly4cols2rows on transparent1536x1024canvas, allsprites fully padded inside384x512cells, no cropping. All eight faces same direction. NO text, guide colors, stick figures, diagram bones, panels, labels, shadows or ground scenery. Natural body bob small. No whole character mirroring, no repeated near-leg stride on both halves.
```
+

## 대기 프롬프트

```text
Use case: identity-preserve.
Image1 is the FINAL MOVEMENT SHEET character anchor; image2 is the original approved costume reference.
Create a transparent pixel-art IDLE animation sheet of EXACTLY4frames in a2x2grid on1024x1024canvas (512x512cells). Match image1's SAME stocky2.5head-tall barbarian, SAME tiny stern face, spiky brown hair, tan muscular bare chest, tribal tattoo on near shoulder/arm, brown diagonal harness silver buckle, red arm band, cream fur trim, brown pants and brown fur-trimmed/red-banded boots, red loincloth. All four sprites face screen-right in identical front-right3/4view as image1. No red shoulder armor, no changes of outfit.
Stationary feet planted apart on the SAME ground baseline in all4frames. Slight relaxed idle breathing only: neutral / chest raised about1nativepixel / neutral / chest relaxed about1nativepixel. Keep head and shoulders coherent, no leg stepping, no exaggerated bouncing. Same head size and proportions in allframes.
Carry the same SINGLE axe from image1: purple-grey blade ABOVE waist-height gripping fist on screen-right, long brown wooden shaft angled upward outward. Far hand LOW beside waist with relaxed bent elbow, free tattooed hand resting naturally beside hip. NEVER hand up beside face. Blade above fist, bottom shaft clears ground. Exact axe silhouette and proportions consistent with movement sheet.
Style: same actual coarse pixel-art clusters and dark outlines as image1, about80nativepixels character height, no smooth rendering, no decorative complexity. Character occupies about430sourcepixels height from hair to boots within each512squarecell, ample margin for entire axe and boots. All4cells equally framed and centered, use identical size/groundline. No labels, numbers, text, grid lines, background, shadows or drawn checkerboard. Genuinely transparent RGBA.
```


## 의상 일관성 보정 프롬프트

```text
Use case: precise-object-edit. Image1 is the edit target: a correctly posed 8-frame barbarian movement cycle. Image2 is the approved outfit reference.
Retouch ONLY the LOWER-BODY CLOTHING COLOR/DETAILS of image1. Preserve every existing leg pose, foot/knee position, occlusion, silhouette, frame location, head, face, torso, arms, weapon, hairstyle and pixel grid EXACTLY. Do not regenerate the poses.
The character wears the SAME brown shorts/pants in ALL8frames. In frames1,2,3,5,7,8 the near upper thigh/knee has mistakenly become bare peach skin. Repaint those existing thigh surfaces as the matching dark brown SHORTS fabric from frame4/6, with pixel shading following the existing knee shapes. The pale fur trim at the boot tops stays intact. Both thighs remain clothed brown in every pose. Do not move any pixels at the outer leg contours. Preserve red loincloth, leather boots, fur cuffs, red boot bands, grey tattoo.
CRITICAL: frame1/2 near thigh points down-RIGHT, frame5 near thigh points down-LEFT, frame7 near knee is lifted. Keep all these different poses, do not turn them into copies. 4cols2rows,8frames, fully transparent background, no text, no shadows, no extra content. Only color/material correction, not anatomy or camera change.
```
