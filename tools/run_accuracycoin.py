#!/usr/bin/env python3
"""Run the full suite from a user-supplied ROM; save a native PPM screenshot."""
import argparse
import json
import re
import ctypes as c
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument('library'); p.add_argument('rom'); p.add_argument('output'); p.add_argument('--frames',type=int,default=3600); p.add_argument('--results-asm'); p.add_argument('--results-json'); a=p.parse_args()
l=c.CDLL(str(Path(a.library).resolve())); l.in_create.restype=c.c_void_p
for name,args in [('in_load_file',[c.c_char_p]),('in_run_frame',[]),('in_framebuffer',[]),('in_set_input',[c.c_void_p]),('in_set_mute',[c.c_int]),('in_destroy',[])]:
    getattr(l,name).argtypes=[c.c_void_p]+args
l.in_framebuffer.restype=c.POINTER(c.c_uint32); l.in_destroy.restype=None
s=l.in_create()
if not s: raise RuntimeError('allocation failed')
def frames(n):
    for _ in range(n):
        r=l.in_run_frame(s)
        if r: raise RuntimeError(f'frame failed: {r}')
try:
    if l.in_load_file(s,str(Path(a.rom).resolve()).encode()): raise RuntimeError('ROM load failed')
    l.in_set_mute(s,1); frames(120)
    buttons=(c.c_uint8*2)(8,0); l.in_set_input(s,buttons); frames(3)
    buttons[0]=0; l.in_set_input(s,buttons); frames(a.frames)
    pixels=l.in_framebuffer(s); data=bytearray()
    for v in pixels[:256*240]: data.extend(((v>>16)&255,(v>>8)&255,v&255))
    Path(a.output).write_bytes(b'P6\n256 240\n255\n'+data)
    if a.results_asm:
        if not a.results_json: raise ValueError('--results-json required')
        l.in_debug_peek_cpu_ram.argtypes=[c.c_void_p,c.c_uint16]
        l.in_debug_peek_cpu_ram.restype=c.c_uint8
        asm=Path(a.results_asm).read_text(encoding='utf-8-sig')
        addresses={k:int(v,16) for k,v in re.findall(r'^\s*(result_\w+)\s*=\s*\$([0-9a-fA-F]+)',asm,re.M)}
        rows=[]
        for line in asm.splitlines():
            match=re.match(r'\s*(?:table|tblf1|tblf2)\s+"([^"]+)".*?\b(result_\w+)\b',line)
            if not match: continue
            name,key=match.groups(); address=addresses.get(key,0)
            if not 0x400<=address<0x500: continue
            raw=l.in_debug_peek_cpu_ram(s,address)
            rows.append(dict(name=name,key=key,address=address,raw=raw,status='SKIP' if raw==255 else 'PASS' if raw&1 else 'FAIL'))
        Path(a.results_json).write_text(json.dumps(rows,indent=2)+'\n')
finally: l.in_destroy(s)
