# Local TripoSR experiment

2026-10-08 cleanup: unused generated body/head assemblies were removed. All
scripts, configuration presets, reference images and the ignored local runtime
are retained. Version paths below describe historical output; regenerate the
inputs or edit preset paths before reusing an assembly recipe. The active player
uses the Hunyuan pipeline described in `Assets/README.md`.

Official source: https://github.com/VAST-AI-Research/TripoSR
Pinned tested checkout: `107cefdc244c39106fa830359024f6a2f1c78871`.
Weights: `stabilityai/TripoSR` on Hugging Face, downloaded locally.

The isolated Python environment, upstream source and model caches live in `.runtime/`, ignored by Git. No game runtime dependency is added. `setup.ps1 -Python <Python-3.12-executable>` creates the environment. PyTorch 2.7.1 CUDA 12.8 targets the RTX 5060 Laptop GPU.

Run from repository root:

```powershell
& Tools/TripoSR/.runtime/venv/Scripts/python.exe Tools/TripoSR/run_local.py --image Assets/Characters/player_sprite/v003/idle_concept.png --output Assets/Characters/player_triposr/v001
& 'C:/Program Files/Blender Foundation/Blender 5.1/blender.exe' --background --python Tools/TripoSR/render_result.py -- --model Assets/Characters/player_triposr/v001/mesh.glb
```

Use a new output version for each experiment. The wrapper does not overwrite existing meshes. Source images are preserved; upstream rembg preprocessing creates a separate input preview. Generation runs locally, downloading weights/configuration but not uploading the source image.

## Compatibility adaptation

The neural network is upstream TripoSR. Only `torchmcubes` is replaced at import time by scikit-image CPU marching cubes with matching coordinate conversion. This avoids compiling CUDA extensions on Windows. It is not an exact reproduction of upstream triangulation, and extraction timing includes CPU work. Resolution 192 and query chunks of 4096 reduce memory pressure. Vertex colors are exported, not a baked texture atlas. Blender review uses vertex-color emission to display those colors without lighting changes.

Outputs are an unrigged generated mesh, processed input, statistics, Blender scene and rendered angles. Facial likeness, rear geometry, animation topology and suitability for the game must be assessed from results; this is not the current commercial Tripo service.

## Follow-up diagnosis

Blender review now undoes the Y-up GLB import conversion because this upstream mesh is raw Z-up. The reference-facing camera is +X. This fixes the lying-down preview and mislabeled views; raw mesh files remain unchanged.

`--diagnostic-render` writes four direct neural renders without marching cubes. v002 confirmed that direct rendering retains stronger clothing/tattoo detail than the extracted vertex-colored mesh. Surface color transfer and representation contribute to degradation; this does not establish that the neural geometry is production-quality.

`--surface-color` is an experimental normal-ray integration pass. v003 reduced some harsh color transitions but blurred facial detail and did not meet the desired fidelity. It is not enabled by default. Do not treat v003 as an approved replacement.

v002: 46,034 triangles, 23,022 vertices, inference 13.30 seconds, full diagnostic run 33.83 seconds, peak PyTorch allocation 1,939.70 MiB. v003: same topology, full run 25.60 seconds. Timing varies between runs; allocation is not total system GPU usage. Both are unrigged and not watertight. Local execution is validated, character production quality is not.
