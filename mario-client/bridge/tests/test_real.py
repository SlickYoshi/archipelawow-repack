#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Opt-in integration tests. Requires real bridge and locally owned US ROM."""
import argparse
import ctypes as C
import math
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import preview as p

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bridge',type=Path,required=True)
    parser.add_argument('--rom',type=Path,required=True)
    a=parser.parse_args()
    lib=p.bind(a.bridge); data=p.rom_bytes(a.rom); rom=(C.c_uint8*len(data)).from_buffer_copy(data)
    tris=p.load_obj(p.ROOT/'scenes'/'training_room.obj'); f=p.Frame(p.Vec(0,0,0),50); spawn=p.Vec(0,0,.2); u=p.Update()
    mesh=(p.Vertex*3072)(); atlas=(C.c_uint8*(704*64*4))()
    p.check(lib.mb_open(rom,len(rom),f,tris,len(tris),spawn,0))
    def step(yaw=0,x=0,y=0,j=0,b=0,z=0):
        p.check(lib.mb_update(1/30,p.Input(yaw,x,y,j,b,z),C.byref(u)))
        assert u.steps==1
        return [u.events[k].kind for k in range(u.event_count)]
    def reset(yaw=0):
        p.check(lib.mb_load_scene(f,tris,len(tris),spawn,yaw))
        for _ in range(31): step(yaw)
    try:
        reset(); assert abs(u.state.position.z)<.05
        n=p.check(lib.mb_copy_mesh(mesh,3072)); assert n>0 and n%3==0
        assert all(math.isfinite(getattr(mesh[i].position,k)) for i in range(n) for k in 'xyz')
        assert p.check(lib.mb_copy_atlas(atlas,len(atlas)))==len(atlas) and any(atlas)
        print(f'PASS ROM initialization, idle floor, mesh ({n} vertices), RGBA atlas ({len(atlas)} bytes)')
        for yaw,x,y,axis,sign in [(0,0,1,'x',1),(math.pi/2,0,1,'y',1),(0,1,0,'y',-1),(0,-1,0,'y',1)]:
            reset(yaw)
            for _ in range(24): step(yaw,x,y)
            assert sign*getattr(u.state.position,axis)>3
        print('PASS four camera-relative movement directions')
        reset()
        for _ in range(44): step(y=1)
        assert 10<u.state.position.x<12, u.state.position.x
        print(f'PASS one-sided wall collision (stopped at x={u.state.position.x:.2f})')
        reset(); peak=0
        for t in range(100):
            step(j=int(t<4)); peak=max(peak,u.state.position.z)
        assert peak>1 and abs(u.state.position.z)<.1
        print(f'PASS jump and landing (peak {peak:.2f} yards)')
        reset(); events=[]
        for t in range(90):
            for k in step(b=int(t in (0,12,24))): events.append((u.state.tick,k))
        assert [k for _,k in events]==[1,1,2],events
        print('PASS native punch-punch-kick hints:',events)
        reset(); events=[]
        for t in range(100):
            events.extend(step(j=int(t==0),z=int(t==8)))
        assert events.count(3)==1 and abs(u.state.position.z)<.1
        print('PASS ground-pound landing hint (one event)')
        p.check(lib.mb_set_metal(1)); step(); assert u.state.flags&4
        p.check(lib.mb_set_metal(0)); step(); assert not u.state.flags&4
        print('PASS Metal Cap flag set/clear (not visual material or WoW mitigation)')
        reset();p.check(lib.mb_correct(p.Vec(2,2,.2),0)); step(); assert abs(u.state.position.x-2)<.2 and abs(u.state.position.y-2)<.2
        print('PASS local position correction')
    finally: lib.mb_close()
    print('Real-library smoke tests passed; no Warcraft process or network involved.')
if __name__=='__main__': main()
