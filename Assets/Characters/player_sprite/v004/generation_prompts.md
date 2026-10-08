# Sprite v004 generation prompts

## Raised weapon hand revision (2026-10-09)

Use case: identity-preserve. Fix the game sprite atlas using Image 1 (current atlas) as the exact character identity and pixel art reference, Image 2 (approved character) as the required WEAPON-HAND POSE reference.
Deliver ONE transparent RGBA BODY-ONLY animation atlas of exactly 4 columns x 3 rows, 12 sprites total, equal 362x362 cells if possible, canvas 1448x1086. Each sprite about 300px high with large coarse square pixels. No axe painted into the body atlas; the separate axe will be composited later. No labels, text, borders, backgrounds, shadows, or extra body parts.
Preserve the current dark brown hair, tiny angular eyes, 2.5-head squat proportions, tan skin, burgundy shoulder guards/bracers, diagonal brown harness, red waistcloth, small bare lower legs and brown shoes. Same large pixel units in face and body. Same forward-facing near-frontal three-quarter view in every frame. Head, torso, hair and face must stay EXACTLY consistent; no alternate new faces or direction changes.
Critical correction 1: In EVERY FRAME raise the SCREEN-LEFT weapon hand, with elbow bent about 90 degrees and CLOSED FIST beside the face at about cheek/chest upper height, as in approved Image 2. The fist is out to the left of the head, clear of the torso. Keep the grip steady, as if grasping the UPPER shaft of a vertical axe whose blade hangs near the ground. Upper arm down beside shoulder, forearm vertical upward. No hand at the waist, no hand thrust forward at waist level, no horizontal carrying pose. Free screen-right arm moves naturally.
Critical correction 2: The old atlas wrongly keeps the same foot forward. Redraw both legs with CLEARLY ALTERNATING LEFT and RIGHT foot support. Character keeps the same orientation. It must be obvious that column 1 leads with SCREEN-LEFT FOOT and column 3 leads with SCREEN-RIGHT FOOT. Do not repeat the same leg silhouette or simply translate the whole body. BOTH legs change between keyframes.
Row 1 IDLE: 4 subtle breathing poses, both feet planted apart, raised screen-left fist steady. Neutral head, small shoulder rise then return, no walking.
Row 2 WALK, looping sequence:
column 1: SCREEN-LEFT foot steps forward, projected clearly lower and left; SCREEN-RIGHT foot is behind, higher and right.
column 2: passing pose; left foot supporting, right foot lifted just above ground and moving forward, legs near each other.
column 3: SCREEN-RIGHT foot steps forward, projected clearly lower and right; SCREEN-LEFT foot is behind, higher and left. This must be the OPPOSITE leg silhouette of column 1.
column 4: opposite passing pose; right foot supporting, left foot lifted just above ground and moving forward.
Row 3 RUN, looping sequence with a small torso lean:
column 1: SCREEN-LEFT knee/foot leads forward with larger lift; right leg bent behind.
column 2: left foot landing and carrying weight; right knee advancing with brief body rise.
column 3: SCREEN-RIGHT knee/foot leads forward with larger lift; left leg bent behind. OPPOSITE leg silhouette of column 1.
column 4: right foot landing and carrying weight; left knee advancing with brief body rise.
Keep legs short, do not stretch anatomy, red cloth may swing slightly. Keep a FIXED root and ground baseline per cell, small realistic bob only, no drifting to one side, no clipping. Similar stride extent and source scale in both lead-leg frames. Same pixel palette throughout, thick near-black outline, hard discrete pixel clusters, no smoothing/gradients. Genuine transparency outside silhouettes. Make alternating footfall and raised upright-axe grip the priorities.

The generated half-cycle still repeats one leading leg. The preview experiments
with reflecting only a hip/leg mask. This is NOT an approved walk cycle: it breaks
depth/hip continuity and leaves the carrying hand fixed beside the face.
No final runtime atlas was exported. This rejected experiment is retained for
comparison; the replacement is developed separately in `../v005`.

2026-10-09. Built-in image generation, transparent_background=true.
Reference: approved_reference.png. Previous image assets are preserved.

## Body atlas

Use case: identity-preserve.
Asset type: transparent game sprite animation atlas.
Input image 1 is the APPROVED character design; faithfully preserve its 2.5-head squat proportions, simple square face and tiny angular eyes, short dark brown spiky hair, tan skin, chunky burgundy shoulder guards and wrist guards, diagonal dark leather chest strap, burgundy waistcloth, short bare lower legs and small brown low boots. Do not add fur, new accessories, complex anatomy or a tattoo absent from this approved design.
Generate exactly TWELVE full-body sprites of THIS SAME character on a genuinely transparent RGBA background. Remove the axe entirely from every frame, but keep the gripping hand closed for a separately composited weapon. Main weapon hand is the screen-left hand as in the reference. Render EMPTY space between sprites with zero alpha, no checkerboard drawing, no backdrop, no shadows, no labels, no text.
Atlas layout: exactly FOUR columns and THREE rows of equal rectangular cells. Image intended size 1024x768, each cell 256x256. Exactly one sprite per cell, entirely contained in cell with comfortable transparent margins; same character height and same pixel scale in all cells, aligned root positions at bottom center of each cell. Character is front-facing with the very slight three-quarter turn from the reference in ALL 12 frames; NO back/side direction changes.
Row 1: four IDLE breathing cycle keyframes, neutral upright idle, subtle rise of shoulders and return, feet fixed on ground, no large pose changes.
Row 2: four WALK cycle keyframes in order: left leg forward/right back; passing pose left leg grounded and right knee advancing; right leg forward/left back; opposite passing pose. Same camera facing and centered in-place animation; short deliberate steps, natural opposite free-arm swing. Keep weapon hand stable at side, slight swing only.
Row 3: four RUN cycle keyframes in order: left-forward stride; passing/flight; right-forward stride; opposite passing/flight. Moderate torso lean and stronger short-leg lift; unmistakably different leg silhouettes from walk, no stretched legs, same height proportions, same face.
Art is economical authentic coarse PIXEL ART matching reference, thick 1-source-pixel near-black stepped outline, clear hard-edged square pixel clusters at an intended logical character height about 48 pixels, enlarged nearest-neighbor. Face and body share ONE uniform coarse pixel grid. Very limited palette, 2-3 flat shades per material, no gradient, blur, photorealism, painterly detail or antialiasing. All twelve frames have identical hair shape, outfit, head size, face and palette. No weapon, no shield, no detached extra body parts, no overlapping frames. This should be usable as evenly spaced atlas frames, NOT a decorated concept sheet.

## Separate axe

Use case: precise-object-edit. Asset type: standalone transparent pixel-art equipment sprite.
Input image is the approved barbarian design. Isolate and redraw ONLY HIS AXE faithfully as a separate sprite. No character, no hand, no arm, no glove. Same plain pale wood shaft, single blocky PURPLE-GREY iron blade located at the LOWER END, blade protrudes to the LEFT of the vertical shaft, dark near-black thick stepped pixel outline, small lilac edge highlights. Match the reference axe's simple broad rectangular/bearded chopping silhouette; do not turn it into a double axe, scythe, sword, curved ornate fantasy weapon, or add decoration. Keep shaft vertical and the rectangular blade low, as held in the approved image. In the reference the raised screen-left hand grips near the UPPER part of the pale shaft, so leave a visible long bare shaft above the blade for gripping. Exactly ONE axe centered, full silhouette inside image, moderate transparent padding. Genuine RGBA transparency outside the axe with no backdrop, checkerboard illustration, ground shadow, text or labels. Uniform low-resolution square pixel grid matching the approved sprite: approximately 12-16 logical pixels wide and 40-44 logical pixels tall, enlarged with nearest neighbor. Compact palette with 2-3 flat shades per material, no gradient, blur, smoothing, fine texture or antialiasing. Preserve pixel clusters, not a high-resolution illustration.
