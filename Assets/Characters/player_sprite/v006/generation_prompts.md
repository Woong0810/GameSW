# v006 생성 기록

내장 image_gen 사용. imagegen 스킬의 입력 역할 분리와 비파괴 버전 저장을 적용했다.
왼쪽 큰 일러스트는 제외하고 오른쪽 작은 세 모습만 디자인 참고로 지정했다.
모델링·게임 적용은 하지 않았다. 생성 PNG를 수정하지 않고 프로젝트에 복사했다.

## 이동 시트

입력: v005/move_atlas.png(포즈 편집 대상), approved_reference.png(작은 삼면도 외형 참고).
선택 출력: exec-83b3b91f-9da6-4aee-9e0a-b1540b68cd0b.png → move_atlas.png.

```text
Use case: style-transfer
Asset type: animated barbarian pixel sprite atlas for game prototype.
Input images: Image 1 is the EDIT TARGET, the existing eight-frame movement atlas. Image 2 is the ONLY new character-design reference. IMPORTANT: use ONLY the three SMALL figures labelled FRONT, SIDE, BACK in the RIGHT column of Image 2. Completely IGNORE the large left illustration. Do not include labels or any reference-sheet framing in output.
Primary request: Redraw every character in Image 1 to look like those small coarse pixel sprites, preserving the eight distinct locomotion poses and the low axe carry pose. Keep one front-right three-quarter viewing direction. Do not draw a front/side/back sheet: those are design references for this one-direction animation.
Appearance: approximately 2.5 heads tall, squared simple tan face with black vertical tiny eyes and thick stern black eyebrows, no white sclera or shiny anime eyes. Short brown spiky hair built from a few large pixel clusters, not individual strands. Compact bare chest with very economical shading. Simple muted grey-brown tribal tattoo on the same visible shoulder/arm. Dark brown diagonal harness and silver round belt buckle. Dark brown SHORT shorts, exposed tan knees between shorts and short fur-topped brown boots, red hanging loincloth. Red/dark-brown wrist guards and cream fur trim. Match the small reference proportions and level of simplification, NOT the big muscular illustration.
Style: strong chunky authentic low-resolution pixel-art appearance, uniform grid, flat limited color clusters, hard stair-stepped edges, dark outlines, 2-3 shade steps per material, no smooth gradients, no fine rendering, no blurry painterly detail.
Layout invariants: 1536x1024 landscape RGBA transparent atlas, exactly four columns and two rows, eight equally spaced cells of384x512 in reading order. Full character and axe stay entirely inside each cell, same framing, consistent scale and identity. No ground shadow, no background, no extra elements or text.
Movement invariants: preserve each original pose's leg identity/contact and bent recovery knee; frames1-4 and5-8 are OPPOSITE leg half-cycles, not duplicate poses or mirrored whole-body copies. Frame1 near leg forward/far back; frame3 near leg supports/far knee lifted; frame5 near leg back/far forward; frame7 far leg supports/near knee lifted. Preserve opposite free-arm swing. No stretching legs or changing camera direction between frames.
Weapon invariants: keep brown axe shaft grasped low near waist by the screen-right hand, blade above the hand pointing outward, relaxed bent elbow; no raised fist near face, no impossible wrist, no weapon waving. Keep existing blade size and orientation.
Only change character appearance and simplify its pixel style; keep the distinct pose cycle, atlas layout and sensible weapon grip. Output genuinely transparent background.
```

## 대기 시트

입력: v005/idle_atlas.png(포즈 편집 대상), 새 참고 이미지, 선택한 v006 이동 시트(외형 일치).
선택 출력: exec-c64b5db7-1e92-409a-9061-e6173bbd5009.png → idle_atlas.png.

```text
Use case: style-transfer
Asset type: four-frame idle barbarian sprite atlas.
Input images: Image 1 EDIT TARGET is existing four-frame idle sheet. Image 2 new character design reference: use ONLY the three SMALL FRONT / SIDE / BACK characters in the RIGHT column, completely IGNORE the large left illustration. Image 3 is the selected new movement sheet, match its simplified character identity, hair/face, outfit, pixel density, palette and axe.
Primary request: redraw Image1 into the same simplified chunky pixel character as Image3, based on small reference figures of Image2. Keep front-right three-quarter direction and four subtle breathing idle poses, feet planted, no foot stepping.
Appearance: short brown chunky spiky hair with few shades, simple squared tan face, tiny black vertical eyes with stern black eyebrows, no white eye highlights. Approximately2.5heads tall, compact bare chest, simple muted tribal tattoo on same visible shoulder and upper arm, brown diagonal harness, silver round belt buckle, dark brown SHORT shorts and exposed tan knees, red hanging loincloth, red/brown wrist guards with cream fur trims, compact fur-top brown boots. Ignore detailed anatomy of large left illustration. Uniform crisp coarse pixel grid, flat color clusters and limited shading.
Preserve relaxed low screen-right hand at waist grasping diagonal brown axe shaft, blade ABOVE hand pointing outward; same axe size/design as Image3. Free fist relaxed at side, no fist near face. No cartoon stretching. Four frames differ only subtly in chest breathing and small cloth follow-through, stable head/weapon and consistent grounded soles.
Layout: square1024x1024 RGBA with genuinely transparent background, exactly2columns2rows equal512square cells, one full-body character and axe entirely within each cell, consistent scale and groundline with about24px bottom margin. No text, labels, shadows, gridlines or extra elements. Do not include front side back poses; these serve only as identity references.
```

생성 원본 경로: C:/Users/ChanWoong/.codex/generated_images/01a07b27-7074-7631-bb07-2fa442f65e27/.
요청한 대기 크기는1024×1024이나 실제 출력1254×1254을 측정해 메타데이터에 반영했다.
투명도를 유지하며 미리보기에서만 최근접 샘플링과 알파 정규화를 수행한다.

