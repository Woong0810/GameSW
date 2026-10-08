# Hunyuan3D-2mv local shape trial

2026-10-08 cleanup: unused texture/UV trials and old rigs were removed. Retained
inputs/final assets are listed in `Assets/README.md`. Scripts are preserved; old
version examples below are historical recipes, not a list of retained outputs.
The current game pipeline uses uv_rebuild_v012 and rig_v005 (11 bones, preserved Walk and fixed-length Run legs); export commands and
runtime validation are in `SimpleGame/Assets/Characters/README.md`.

Official source: https://github.com/Tencent-Hunyuan/Hunyuan3D-2
Tested source checkout: `f8db63096c8282cb27354314d896feba5ba6ff8a`.
Weights: https://huggingface.co/tencent/Hunyuan3D-2mv

`run_multiview.py` processes front/left/back images with local U2Net, aligns foreground height on transparent square canvases, and runs the official FP16 multiview shape model. Seed 42, 30 steps, marching cubes resolution 256, query chunks 2048, CPU model offload. It downloads only config and FP16 safetensors, avoiding the redundant checkpoint file. Inputs are not uploaded.

The `.runtime` directory is ignored by Git. Its dedicated Python environment references the existing TripoSR runtime's packages through `triposr_runtime.pth` to reuse PyTorch 2.7.1 CUDA 12.8 without downloading another copy. Hunyuan-specific packages are installed in its own environment: diffusers 0.32.2, accelerate 1.4.0, huggingface-hub 0.34.4, pymeshlab 2025.7.post1. This environment requires the existing TripoSR runtime; it is not a standalone portable installation.

Run from repository root:

```powershell
& Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe Tools/Hunyuan3D/run_multiview.py --input Assets/Characters/player_concept/multiview_v001 --output Assets/Characters/player_hunyuan/multiview_v001
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python Tools/Hunyuan3D/render_shape.py -- --model Assets/Characters/player_hunyuan/multiview_v001/mesh.glb
```

Choose a new output directory for another generation; existing meshes are not overwritten. Processed inputs are reused for interrupted runs. `render_shape.py` creates neutral clay previews and a Blender review file using the standard GLB Y-up import. Shape only: no texture generation, rigging, retopology, or game integration. Generated assets retain the applicable upstream model license; review it before distribution.

Compatibility: the pinned upstream CPU-offload helper references a missing `components` attribute. The runner instead attaches Accelerate `cpu_offload_with_hook` to conditioner, diffusion model, and VAE in order, and explicitly sets the execution device to CUDA. Upstream model weights and network architecture are unchanged. `hf-xet` 1.6.0 is also available for future downloads. The FP16 weights are approximately 4.93 GB.

## Reference texture trial

Legacy correction output was `Assets/Characters/player_hunyuan/textured_v011`.
This mixed-projection experiment is superseded by the UV rebuild below and was
removed with the earlier texture experiments during cleanup.

`texture_multiview.py` runs in Blender. It imports the simplified GLB, creates front/back/left projection coordinates from the aligned reference cutouts, extends opaque boundary colors, blends view projections, smart-unwraps the mesh and bakes a 2048px base-color atlas. The exported `character.glb` uses a standard rough Principled material; `review.blend` uses emission for direct color inspection. This is local reference projection, not Hunyuan's neural texture-generation model. Independent source views are not geometrically identical, so side seams/stretching can remain. Existing outputs are preserved.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python Tools/Hunyuan3D/texture_multiview.py -- --model Assets/Characters/player_hunyuan/multiview_v003/mesh.glb --images Assets/Characters/player_hunyuan/multiview_v001 --output Assets/Characters/player_hunyuan/textured_v003
```

## Anatomical UV and texture rebuild

Skin-tone follow-up: `uv_rebuild_v012` replaces the arbitrary orange arm/hand
color with the median skin color sampled from the clean front chest. Fur cuffs,
tattoos, leather and deep armpit shadows are excluded from sampling. Simplified
skin no longer receives an additional baked directional-darkening pass; its
volume is shaded by the exported material and scene lights. Geometry, UV layout,
clothing and triangle counts are unchanged from v010. v011 was a rejected local
nearest-color experiment because cuff colors contaminated the hand samples.

`rebuild_uv_texture.py` keeps the simplified geometry but rebuilds the atlas:

- Seven anatomical UV panels, including separately allocated front/back head panels.
- Projection islands within each panel; folded triangle interiors are detected at 4096px and relocated to a reserved panel. `audit_uv.py` independently checks the resulting atlas.
- Exclusive reference ownership per face: front, back, or the left-arm reference. No crossfade of independently drawn views. The tattooed upper arm has one reference instead of duplicated front/back tattoos.
- Unobserved surfaces use color continuation over mesh edges. Correct sRGB-to-linear conversion prevents washed-out vertex colors.
- Hands, bracers, boots and the plain right upper arm use simple continuous material colors/bands with broad surface shading and local AO rather than stretched illustration details.
- A single 2048px base-color atlas and one rough material are exported to GLB. Bake margin is 2px; distant mip/LOD behavior still needs game-side review.

Latest output: `Assets/Characters/player_hunyuan/uv_rebuild_v012`. Versions v001–v011 were diagnostic iterations and were removed. Representative `preview_*.png` and `studio_three_quarter.png` are actual mesh renders, not source illustrations. The editable baking scene is `bake_source.blend`; redundant review/studio scenes were removed. Source illustrations are `multiview_v001/input_*.png`. The mesh remains 17,998 triangles. Original shape and registration limitations remain; a clean UV audit does not guarantee every illustrated feature fits the geometry. Rigging and runtime export are separate later stages.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python Tools/Hunyuan3D/rebuild_uv_texture.py -- --model Assets/Characters/player_hunyuan/multiview_v003/mesh.glb --images Assets/Characters/player_hunyuan/multiview_v001 --output Assets/Characters/player_hunyuan/uv_rebuild_NEW
& Tools/Hunyuan3D/.runtime/venv/Scripts/python.exe Tools/Hunyuan3D/audit_uv.py Assets/Characters/player_hunyuan/uv_rebuild_v012/uv_audit.npz --resolution 4096
```

The generator refuses to overwrite an existing `character.glb`. Retain the `.py` scripts for reuse. PNG UV-layout export requires a GUI in Blender 5.1, so the background workflow exports SVG instead.
