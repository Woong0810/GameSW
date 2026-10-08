# Walk and Run

Superseded by rig_v005: Run leg translation here caused visible stretching.
This directory is retained only as the previous iteration, not a runtime source.

Walk in this version was rejected in favor of rig_v003's shorter walk. Runtime
player.walk is exported from rig_v003; player.run still uses this version.
The table below records this saved version, not the active Walk configuration.

Same approved texture, mesh and nine-bone skin; two separate authored actions.

| Clip | Authored duration | Distance / model height | Stance fraction | Foot lift / height |
| --- | --- | --- | --- | --- |
| Walk | .75 s | .80 | .58 | .065 |
| Run | .55 s | 1.35 | .36 | .145 |

Both start at left foot touchdown. Walk has longer ground contact; Run has
forward torso lean, bent elbows, higher recovery and shorter ground contact.
The saved `player.blend` contains both editable actions; `player.glb` exports
both. `walk_0..3.png` and `run_0..3.png` are actual quarter-cycle mesh renders.
Tools/Hunyuan3D/rig_player.py generates this version from uv_rebuild_v012.

The existing compact rig uses rigid boot/shin translation targets and blended
knees. It does not have separate foot/toe bones or world-space terrain IK.
Do not interpret a passing sole-contact test as a full artistic animation review.

Export each selected action using export_player_animation.py --clip Walk/Run.
At 2.10 m height, full-cycle travel is 1.68 m / 2.835 m. Default 2.6 / 5.2 m/s
movement gives approximately 1.55 / 1.83 cycles/second. Clip phases stay aligned
during runtime quaternion blending; playback distance blends at the same weight.
Starting/stopping fades to the rest pose, not an additional Idle action.
