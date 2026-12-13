#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run controller mapping -> actual native simulation using synthetic pad states."""
import argparse,ctypes as C,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import preview as p,controller as c

def main():
    a=argparse.ArgumentParser();a.add_argument('--bridge',required=True,type=Path);a.add_argument('--host',required=True,type=Path);a.add_argument('--rom',required=True,type=Path);a=a.parse_args()
    lib=p.bind(a.bridge);host=c.bind_host(a.host);data=p.rom_bytes(a.rom);rom=(C.c_uint8*len(data)).from_buffer_copy(data);tris=p.load_obj(p.ROOT/'scenes'/'training_room.obj');f=p.Frame(p.Vec(0,0,0),50);spawn=p.Vec(0,0,.2);u=p.Update();out=c.ClientFrame();pad=c.Pad();pad.connected=1
    p.check(lib.mb_open(rom,len(rom),f,tris,len(tris),spawn,0));ctx=15
    def step(buttons=0,ly=0,lt=0,context=ctx):
        pad.buttons=buttons;pad.ly=ly;pad.lt=lt
        p.check(host.mc_tick(pad,context,1/30,0,C.byref(out),C.byref(u)))
        return [u.events[k].kind for k in range(u.event_count)]
    def reset():
        p.check(lib.mb_load_scene(f,tris,len(tris),spawn,0));host.mc_reset_input()
        for _ in range(31):step()
    try:
        reset()
        for _ in range(24):step(ly=32767)
        assert u.state.position.x>3;full=u.state.position.x
        reset()
        for _ in range(24):step(ly=16000)
        partial=u.state.position.x;assert 0<partial<full,(partial,full)
        print(f'PASS controller analog speed native motion: half={partial:.2f}, full={full:.2f} yards')
        reset();events=[]
        for i in range(90):events.extend(step(c.B if i in (0,12,24) else 0))
        assert events==[1,1,2],events
        print('PASS controller punch-punch-kick through native simulation',events)
        reset();peak=0
        for i in range(100):step(c.A if i<4 else 0);peak=max(peak,u.state.position.z)
        assert peak>1 and abs(u.state.position.z)<.1
        print(f'PASS controller jump and landing, peak={peak:.2f} yards')
        before=u.state.tick;step(c.B,context=ctx|c.MENU);assert u.steps==0 and not out.active
        step(c.B);assert u.steps==1 and u.state.tick==before+1 and not out.motion.attack
        step(context=ctx&~c.FOCUS);assert not u.steps and not out.actions
        print('PASS no simulation ticks in menu/inactive context; held B suppressed on resume')
    finally:host.mc_stop_vibration();lib.mb_close()
if __name__=='__main__':main()
