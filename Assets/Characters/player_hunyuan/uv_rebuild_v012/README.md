# Skin-color correction

Actual 3D model outputs, not reference illustrations.

The simplified upper arm and hands now use the median color of unobstructed
front-chest skin: sRGB (0.987595, 0.730907, 0.563785), approximately #FCBA90.
Their old arbitrary orange color and extra baked darkening are removed.
Clothing, mesh geometry, UV layout and other reference textures are unchanged.

- character.glb: one material, 17,998 triangles, embedded 2048px atlas; reload verified.
- studio_three_quarter.png: standard material under studio lights, actual mesh.
- preview_front.png / preview_three_quarter.png: unlit texture inspection, actual mesh.
- bake_source.blend: editable materials before baking.
- UV audit at 4096px: zero overlapping interior pixels, no invalid/out-of-range UVs.

Generated with Tools/Hunyuan3D/rebuild_uv_texture.py. Unused previous outputs and
redundant review/studio scenes were removed; bake_source.blend remains editable.
This stage only rebuilds texture; rig_v003 and runtime packages are separate outputs.
Simplified skin has less painted detail than
the torso; the correction is color matching, not an anatomy or detail rebuild.
