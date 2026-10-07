# Runtime player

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

The PLY2 package now has nine bones and up to four normalized weights per vertex.
GPU skinning now reads the offline-compiled `player.walk` animation clip,
blended back to the rest pose when movement stops. Shift and speed changes
change cadence through actual collision-resolved travel, not limb amplitude.
One cycle covers clip distance × rendered character height. The existing axe follows the +X
forearm pose. Attack-specific animations and final equipment sockets remain future work.
The editable armature and Walk action are in
`Assets/Characters/player_hunyuan/rig_v003/player.blend` (also exported as GLB).
`player_rig.py` shares the skeleton and weight rules between Blender and packaging.

Re-export after editing the Blender Walk action (retain bone names/rest pose):

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python Tools/Hunyuan3D/export_player_animation.py -- --source Assets/Characters/player_hunyuan/rig_v003/player.blend --output SimpleGame/Assets/Characters/player.walk
& Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe Tools/Hunyuan3D/check_player_animation.py
```

The build copies both mesh and walk files. PAN1 stores a skeleton compatibility
table, cycle duration, unit-height travel distance, and 61 sampled rigid skin
transforms (translation + quaternion). Runtime uses shortest-path normalized
quaternion interpolation, not matrix interpolation or gait sine formulas.
Missing/invalid animation logs a warning and keeps the textured bind pose.
This is an offline Blender-to-engine pipeline, not a general-purpose GLB loader.

The simple nine-bone gait keeps boots level with translated shin targets and a
linear stance phase; it is not a full anatomical leg/foot IK rig. The external
whole-body bob was removed. Straight, steady travel has numerically stationary
sole vertices during stance. Turning, stopping/rest-pose blending, uneven ground,
and extreme debug speeds are not covered by a world-space foot-lock solver.
Running currently uses a faster Walk, not a separate Run clip.

Cadence is capped at 1.4 cycles/second walking and 2 cycles/second with Shift.
The original travel speed and debug speed controls are unchanged. At speeds
above clip distance × rendered height × cadence cap, distance matching is
deliberately relaxed: some sliding remains, but limbs no longer cycle at 10+ Hz.
The stationary-sole validation above describes uncapped distance-matched playback,
not high-speed gameplay. A longer-stride Run clip is a future improvement.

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
