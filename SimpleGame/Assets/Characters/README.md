# Runtime player

## Current gameplay body: boxes

The player now uses `SimpleGame/BoxPlayerModel.h`: twenty rigid cuboids,
240 triangles, one static GPU buffer and one body draw call. Rest-pose feet
start at zero and the hair reaches unit height, scaled to **2.10 metres**.
Face shading uses the same light direction as the city's procedural boxes.
A single white texel replaces the detailed body texture at runtime.

`PrototypePlayerModel.cpp` reads the eleven-bone table from `player.walk`
and retains the existing Walk, Run and Attack clips. Each box follows one
bone, including separate feet and hands. The +X hand encloses the existing
axe grip `(0.277, 0.353, 0.025)` and shares bone 6 with the equipment.
Weapon dimensions, diagonal swing, blade trail and hit geometry remain on
the same equipment transform. Actor scale, cave lighting, movement cadence,
collision (height 2.10 m / radius .42 m), damage and UI remain unchanged.

The previous detailed mesh/source and reusable authoring scripts are retained
for future use; gameplay does not open `player.mesh` or upload its texture.
Missing/corrupt Walk data uses the legacy procedural boxes. A missing Attack
or axe package still disables attacks with the existing warning.

Read-only checks: `Tools/Hunyuan3D/check_box_player.py`,
`check_player_attack.py` and `check_axe_sweep.py`. The box check replays the
packaged clips to inspect floor clearance and the shared hand attachment;
it is not a C++ build or game rendering test. The user builds and plays.

## Previous detailed body / retained authoring pipeline

Character dimensions use 1 world unit = 1 metre, centralized in
`CharacterDimensions.h`. Player rendered asset height is 2.10 m in all scenes;
resident shared meshes are 1.80 m including hair. Goblin 1.30 m, gnome 1.05 m
(plus .23 m hat), ghoul 1.95 m, blade wolf back 1.05 m / blade tip 1.65 m.
Monster dimensions retain the existing species silhouettes; these are prototype
art values, not newly asserted lore. Building meshes/transforms are unchanged.
Player equipment/fallback mesh, collision height/radius and walk-distance scale
use the same player size. NPC collision height follows the resident mesh; its
larger horizontal radius remains a pedestrian spacing margin, not body width.

`player.mesh` is exported from `Assets/Characters/player_hunyuan/uv_rebuild_v012/character.glb`.
It contains a grounded, unit-height +Y-up/+Z-front mesh and one RGBA texture.
17,998 triangles, 2048 x 2048 texture, one static GPU buffer, one draw call.

Regenerate from repository root:

```powershell
& Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe Tools/Hunyuan3D/export_game_player.py --source Assets/Characters/player_hunyuan/uv_rebuild_v012/character.glb --output SimpleGame/Assets/Characters/player.mesh
```

The build copies this file beside the executable under Assets/Characters.
The game needs neither Blender nor Python. Missing/corrupt data retains the old
procedural player and logs a warning. UI alpha-mask rendering is separate from
the new RGB-texture path. Player Actor transform, ground height, existing collision,
equipment geometry, transparency ordering and cave darkness are retained.

The PLY2 package now has eleven bones and up to four normalized weights per vertex.
GPU skinning reads separate offline-compiled `player.walk` and `player.run` clips.
Shift blends between them at a shared cycle phase; starting and stopping blend
from/to the rest pose. Cadence follows actual collision-resolved travel.
One cycle covers clip distance × rendered character height. The independent axe package follows
the +X forearm through a data-defined grip and rotation. See ../Equipment/README.md.
Attack-specific animations and finger grip poses remain future work.
Both active actions come from `Assets/Characters/player_hunyuan/rig_v005/player.blend`.
Walk preserves v003's deformation; Run now uses fixed-length hip/knee/ankle
chains and separate foot bones. Deploy the new mesh, clips and shader together.
`player_rig.py` shares the skeleton and weight rules between Blender and packaging.

Re-export after editing the Blender actions (retain bone names/rest pose):

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Hunyuan3D/export_player_animation.py -- --source Assets/Characters/player_hunyuan/rig_v005/player.blend --clip Walk --output SimpleGame/Assets/Characters/player.walk
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python-exit-code 1 --python Tools/Hunyuan3D/export_player_animation.py -- --source Assets/Characters/player_hunyuan/rig_v005/player.blend --clip Run --output SimpleGame/Assets/Characters/player.run
& Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe Tools/Hunyuan3D/check_player_animation.py
```

The build copies mesh, walk and run files. PAN1 stores a skeleton compatibility
table, cycle duration, unit-height travel distance, and sampled rigid skin
transforms (translation + quaternion). Runtime uses shortest-path normalized
quaternion interpolation, not matrix interpolation or gait sine formulas.
Missing/invalid Walk logs a warning and uses rest; missing Run falls back to Walk.
Poses are cached for reuse by body rendering and all attached axe vertices.
This is an offline Blender-to-engine pipeline, not a general-purpose GLB loader.

Run uses fixed-length leg IK during authoring and separate foot bones to keep
boots level. Walk preserves the previous short-step motion. The external
whole-body bob was removed. Uncapped straight, steady travel has numerically stationary
sole vertices during stance. Turning, stopping/rest-pose blending, uneven ground,
and extreme debug speeds are not covered by a world-space foot-lock solver.
Walk restores v003's 50% stance, .035-height foot lift and original arm swing. Run has 30% stance,
.09-height lift, .20-radian forward lean and bent elbows. Full-cycle distances
at 2.10 m height are .756 m and 1.512 m. At default 2.6/5.2 m/s travel, cadence
is capped at 1.4 for Walk and 2.2 for Run. Authored durations are 1/.55 s;
playback rate adjusts to travelled distance. Both clips start at left touchdown.

Cadence is capped at 1.4 cycles/second walking and 2.2 cycles/second with Shift.
The restored short walk therefore slides at normal travel speed, as before;
this intentionally preserves the user's preferred motion rather than widening its stride.
The original travel speed and debug speed controls are unchanged. At speeds
above clip distance × rendered height × cadence cap, distance matching is
deliberately relaxed: some sliding remains, but limbs no longer cycle at 10+ Hz.
The stationary-sole validation above describes uncapped distance-matched playback,
not high-speed gameplay. Transitions can still have brief sliding because stride
and pose change during the crossfade. This is not a world-space foot-lock solver.

Current rig work was checked using Blender pose renders, weight normalization,
bind-pose identity, cycle seam and finite-deformation checks. No C++ build or game
execution was performed for this rig update; the user performs those checks.

Rendering diagnostic: `SimpleGame.exe --player-model-smoke` loads the packaged
asset, draws it with the game shader, writes player-model-smoke.ppm to the working
directory and exits. This mode does not alter saves or inventory.

`--player-city-smoke` additionally creates the normal district-7 scene, uses the
walking camera and captures player-city-smoke.ppm. Before the rig update, both checks passed with GL
error 0. Release x64 compilation passed; this machine required `_LINK_=/DEBUG:NONE`
for verification because its MSVC 14.44 PDB linker reports LNK1101. Project debug
settings were not changed. Cave illumination is wired to the existing player
light calculation; interactive movement/combat regression remains a manual check.
