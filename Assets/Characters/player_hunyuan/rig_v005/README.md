# Fixed-length run legs

Current eleven-bone rig adds foot.L / foot.R to the original nine bones.
Mesh topology, UVs and texture are unchanged; boot weights are split from the
shins. Walk retains the approved v003 deformation by copying shin skin transforms
to the corresponding feet. Runtime mesh and BOTH clips must be deployed together.

Run uses two-segment sagittal IK with original hip–knee–ankle lengths. Knees
bend forward; foot targets are rejected if unreachable instead of stretching
the legs. Separate foot bones hold boots level independently of shins. Torso
leans forward .20 radians (11.46 degrees), with .055-height pelvis lowering.
Cycle distance .72 height, stance 30%, swing lift .09 height, duration .55 s.
Walk remains .36 height, 50% stance, .035 lift, one-second authored duration.

At height 2.10 m, Run cycle travel is 1.512 m. The runtime cadence cap remains
2.2 cycles/second, so default 5.2 m/s travel exceeds physical stride matching;
some ground sliding is accepted rather than stretching limbs or racing cadence.

Created by Tools/Hunyuan3D/rig_player.py from uv_rebuild_v012/character.glb.
Editable player.blend and player.glb contain Walk and Run. PNGs are actual poses.
export_game_player.py rebuilds the 11-bone mesh package; export_player_animation.py
exports each named action. check_player_locomotion.py verifies loop/contact,
joint attachment/segment lengths between samples, and unchanged Walk deformation
against committed d598887 assets. Runtime matrix interpolation is quaternion based;
measured between-sample joint error is under .0015 model height (~3.2 mm at 210 cm).
This is authored flat-ground animation, not runtime terrain foot IK.
