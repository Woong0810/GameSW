"""Local three-view shape trial; preserves inputs and refuses mesh overwrite."""
import argparse
import json
import os
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parent
os.environ.setdefault('HF_HOME', str(ROOT / '.runtime/huggingface'))
os.environ.setdefault('U2NET_HOME', str(ROOT.parent / 'TripoSR/.runtime/rembg'))
sys.path.insert(0, str(ROOT / '.runtime/upstream'))

import torch
from PIL import Image
import rembg
from huggingface_hub import hf_hub_download
from hy3dgen.shapegen import Hunyuan3DDiTFlowMatchingPipeline

parser = argparse.ArgumentParser()
parser.add_argument('--input', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--resolution', type=int, default=256)
parser.add_argument('--steps', type=int, default=30)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
if (args.output / 'mesh.glb').exists():
    raise SystemExit('Use a new output directory; mesh already exists.')

started = time.perf_counter()
session = rembg.new_session('u2net', providers=['CPUExecutionProvider'])
images = {}
for view in ('front', 'left', 'back'):
    path = args.output / f'input_{view}.png'
    if path.exists():
        images[view] = Image.open(path).convert('RGBA')
        continue
    rgba = rembg.remove(Image.open(args.input / f'{view}.png').convert('RGB'), session=session)
    bounds = rgba.getchannel('A').point(lambda a: 255 if a > 127 else 0).getbbox()
    if bounds is None:
        raise RuntimeError(f'Empty foreground: {view}')
    crop = rgba.crop(bounds)
    height = 896
    crop = crop.resize((round(crop.width * height / crop.height), height), Image.Resampling.LANCZOS)
    canvas = Image.new('RGBA', (1024, 1024))
    canvas.paste(crop, ((1024 - crop.width) // 2, 64))
    canvas.save(path)
    images[view] = canvas
    print(f'Prepared {view}', flush=True)

del session
print('Loading official multiview weights', flush=True)
files = {name: hf_hub_download('tencent/Hunyuan3D-2mv',
         f'hunyuan3d-dit-v2-mv/{name}') for name in ('config.yaml', 'model.fp16.safetensors')}
pipeline = Hunyuan3DDiTFlowMatchingPipeline.from_single_file(
    files['model.fp16.safetensors'], files['config.yaml'],
    use_safetensors=True, device='cpu', dtype=torch.float16,
)
# Upstream's helper accesses a missing `components` property in this checkout.
from accelerate import cpu_offload_with_hook
hook = None
offload_hooks = []
for component in (pipeline.conditioner, pipeline.model, pipeline.vae):
    _, hook = cpu_offload_with_hook(component, torch.device('cuda'), prev_module_hook=hook)
    offload_hooks.append(hook)
pipeline.device = torch.device('cuda')
torch.cuda.reset_peak_memory_stats()
generation_start = time.perf_counter()
mesh = pipeline(
    image=images, num_inference_steps=args.steps, octree_resolution=args.resolution,
    num_chunks=2048, mc_algo='mc', generator=torch.Generator(device='cuda').manual_seed(42),
    output_type='trimesh',
)[0]
if mesh is None or len(mesh.faces) == 0:
    raise RuntimeError('No surface generated')
mesh.export(args.output / 'mesh.glb')
stats = dict(model='tencent/Hunyuan3D-2mv', seed=42, steps=args.steps,
             resolution=args.resolution, triangles=len(mesh.faces), vertices=len(mesh.vertices),
             watertight=bool(mesh.is_watertight), bounds=mesh.bounds.tolist(),
             generation_seconds=time.perf_counter()-generation_start,
             total_seconds=time.perf_counter()-started,
             peak_allocated_mib=torch.cuda.max_memory_allocated()/1024**2)
(args.output / 'stats.json').write_text(json.dumps(stats, indent=2), encoding='utf-8')
print(json.dumps(stats, indent=2), flush=True)
