# Walk asset v003

Editable player.blend and exported player.glb: same approved textured mesh and
nine-bone skin, revised Walk action (60 fps, frames 1–61, one-second loop).
Created with Tools/Hunyuan3D/rig_player.py; unused earlier rigs were removed in cleanup.

Boots stay level. The stance half-cycle travels backward at constant speed;
the swing half-cycle lifts and returns the foot. One cycle corresponds to .36
unit-height distance. This compact translated-shin solution avoids extra foot
bones but is not a full IK rig. Screenshots walk_01/16/31/46.png are actual renders.

Tools/Hunyuan3D/export_player_animation.py reads the saved Blender action and
compiles player.walk for the game. The game no longer reconstructs this gait with
trigonometric formulas. Editing an action requires re-exporting the clip; editing
the skeleton/weights also requires updating the mesh package. Scale animation
and shear are deliberately rejected by this version of the exporter.
