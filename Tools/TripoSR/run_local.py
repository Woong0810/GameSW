"""Run official TripoSR weights locally; CPU marching cubes avoids CUDA compilation.

The model itself runs on CUDA. Input preprocessing uses upstream background removal.
All downloads/cache stay under .runtime. Generated assets go in the requested directory.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import types

HERE=Path(__file__).resolve().parent
RUNTIME=HERE/'.runtime'
os.environ['HF_HOME']=str(RUNTIME/'huggingface')
os.environ['U2NET_HOME']=str(RUNTIME/'rembg')
os.environ['TORCH_HOME']=str(RUNTIME/'torch')
sys.path.insert(0,str(RUNTIME/'source'))

import numpy as np
import torch
from PIL import Image
from skimage.measure import marching_cubes


def cpu_marching_cubes(volume,level):
    """Match torchmcubes xyz output; upstream subsequently converts back to zyx."""
    vertices,faces,_,_=marching_cubes(volume.detach().cpu().numpy(),level=level)
    return torch.from_numpy(vertices[:,[2,1,0]].copy()),torch.from_numpy(faces.astype(np.int64).copy())


compat=types.ModuleType('torchmcubes')
compat.marching_cubes=cpu_marching_cubes
sys.modules['torchmcubes']=compat
from tsr.system import TSR
from tsr.utils import remove_background,resize_foreground
import rembg


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--image',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--resolution',type=int,default=192)
    parser.add_argument('--diagnostic-render',action='store_true')
    parser.add_argument('--crop',type=int,nargs=4,metavar=('LEFT','TOP','RIGHT','BOTTOM'),
                        help='Pixel crop for a single view from an approved reference sheet')
    parser.add_argument('--surface-color',action='store_true',help='Integrate color along outward surface-normal rays')
    args=parser.parse_args()
    if not torch.cuda.is_available():
        raise RuntimeError('CUDA unavailable; refusing silent CPU model inference')
    args.output.mkdir(parents=True,exist_ok=True)
    if (args.output/'mesh.glb').exists():
        raise FileExistsError('Choose a new output version; mesh.glb already exists')
    torch.manual_seed(42)
    print('GPU',torch.cuda.get_device_name(),flush=True)
    start=time.perf_counter()
    print('Loading official model weights...',flush=True)
    model=TSR.from_pretrained('stabilityai/TripoSR',config_name='config.yaml',weight_name='model.ckpt')
    model.renderer.set_chunk_size(4096)
    model.to('cuda')
    print('Preparing input with upstream background removal...',flush=True)
    session=rembg.new_session(providers=['CPUExecutionProvider'])
    source=Image.open(args.image).convert('RGB')
    if args.crop:
        left,top,right,bottom=args.crop
        if not (0 <= left < right <= source.width and 0 <= top < bottom <= source.height):
            raise ValueError('Crop must be inside the source image')
        source=source.crop((left,top,right,bottom))
    source.save(args.output/'input_view.png')
    cutout=remove_background(source,session)
    cutout=resize_foreground(cutout,.85)
    rgba=np.array(cutout).astype(np.float32)/255
    image=Image.fromarray(np.uint8((rgba[:,:,:3]*rgba[:,:,3:4]+.5*(1-rgba[:,:,3:4]))*255))
    image.save(args.output/'input_preprocessed.png')
    print('Inferring 3D...',flush=True)
    infer_start=time.perf_counter()
    with torch.no_grad():
        codes=model([image],device='cuda')
    torch.cuda.synchronize()
    inference_seconds=time.perf_counter()-infer_start
    if args.diagnostic_render:
        print('Direct neural rendering (no marching cubes)...',flush=True)
        for i,frame in enumerate(model.render(codes,n_views=4,height=192,width=192)[0]):
            frame.save(args.output/f'neural_{i}.png')
    print('Extracting vertex-colored mesh...',flush=True)
    mesh=model.extract_mesh(codes,True,resolution=args.resolution)[0]
    if args.surface_color:
        print('Integrating surface colors along normal rays...',flush=True)
        mesh.fix_normals()
        vertices=torch.tensor(np.array(mesh.vertices),dtype=torch.float32,device='cuda')
        normals=torch.tensor(np.array(mesh.vertex_normals),dtype=torch.float32,device='cuda')
        colors=[]
        with torch.no_grad():
            for first in range(0,len(vertices),512):
                v=vertices[first:first+512];n=normals[first:first+512]
                colors.append(model.renderer(model.decoder,codes[0],v+n*3,-n).cpu())
        mesh.visual.vertex_colors=np.uint8(torch.cat(colors).numpy().clip(0,1)*255)
    mesh.export(args.output/'mesh.glb')
    revision=subprocess.check_output(['git','-C',str(RUNTIME/'source'),'rev-parse','HEAD'],text=True).strip()
    report={'source_image':str(args.image.resolve()),'upstream_commit':revision,
        'model':'stabilityai/TripoSR','torch':torch.__version__,'gpu':torch.cuda.get_device_name(),
        'resolution':args.resolution,'vertices':len(mesh.vertices),'triangles':len(mesh.faces),
        'inference_seconds':inference_seconds,'total_seconds':time.perf_counter()-start,
        'peak_vram_mb':torch.cuda.max_memory_allocated()/1024**2,
        'marching_cubes':'scikit-image CPU adapter; official network unchanged',
        'watertight':bool(mesh.is_watertight),'rigged':False}
    report['color_mode']='normal-ray integration' if args.surface_color else 'point query'
    report['source_crop']=args.crop
    (args.output/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps(report,indent=2),flush=True)


if __name__=='__main__':main()
