#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Local, offline libsm64 bridge demo. No Warcraft process or network connection."""
import argparse
import ctypes as C
import hashlib
import math
import os
from pathlib import Path
import time

US_SHA1 = '9bef1128717f958171a4afac3ed78ee2bb4e86ce'
ROOT = Path(__file__).resolve().parent.parent
class Vec(C.Structure):
    _fields_ = [('x',C.c_float),('y',C.c_float),('z',C.c_float)]
class Triangle(C.Structure):
    _fields_ = [('v',Vec*3),('type',C.c_int16),('force',C.c_int16),('terrain',C.c_uint16)]
class Frame(C.Structure):
    _fields_ = [('origin',Vec),('units_per_yard',C.c_float)]
class Input(C.Structure):
    _fields_ = [('camera_yaw',C.c_float),('stick_x',C.c_float),('stick_y',C.c_float),('jump',C.c_uint8),('attack',C.c_uint8),('crouch',C.c_uint8)]
class State(C.Structure):
    _fields_ = [('position',Vec),('velocity',Vec),('facing',C.c_float),('tick',C.c_uint32),('action',C.c_uint32),('flags',C.c_uint32),('anim_id',C.c_int32),('anim_frame',C.c_int16),('local_health',C.c_int16)]
class Event(C.Structure):
    _fields_ = [('tick',C.c_uint32),('kind',C.c_uint32),('position',Vec),('facing',C.c_float)]
class Update(C.Structure):
    _fields_ = [('state',State),('steps',C.c_uint32),('event_count',C.c_uint32),('dropped_time',C.c_uint32),('events',Event*8)]
class Vertex(C.Structure):
    _fields_ = [('position',Vec),('normal',Vec)]+[(n,C.c_float) for n in 'rgbuv']

def rom_bytes(path):
    data=path.read_bytes()
    if len(data)!=8388608 or hashlib.sha1(data).hexdigest()!=US_SHA1:
        raise ValueError('Expected original US big-endian SM64 .z64 ROM (8 MiB, SHA-1 '+US_SHA1+')')
    return data

def load_obj(path):
    verts=[]; faces=[]
    for line in path.read_text().splitlines():
        a=line.split('#',1)[0].split()
        if not a: continue
        if a[0]=='v':
            if len(a)!=4: raise ValueError('OBJ vertices must contain exactly three coordinates')
            p=Vec(*map(float,a[1:]));
            if not all(math.isfinite(x) for x in (p.x,p.y,p.z)): raise ValueError('Nonfinite vertex')
            verts.append(p)
        elif a[0]=='f':
            if len(a)!=4: raise ValueError('Triangulate OBJ before exporting (three indices per face)')
            ix=[int(s.split('/')[0]) for s in a[1:]]
            if not all(1<=j<=len(verts) for j in ix): raise ValueError('OBJ must use positive, already defined vertex indices')
            faces.append(Triangle((Vec*3)(*(verts[j-1] for j in ix)),0,0,0))
    if not faces or len(faces)>100000: raise ValueError('Expected 1–100000 faces')
    return (Triangle*len(faces))(*faces)

def bind(path):
    handle=None
    if os.name=='nt': handle=os.add_dll_directory(str(path.parent.resolve()))
    lib=C.CDLL(str(path.resolve()))
    lib._dll_directory_handle=handle
    def fn(n,args,ret=C.c_int):
        f=getattr(lib,n); f.argtypes=args; f.restype=ret
    fn('mb_abi_version',[],C.c_uint32)
    if lib.mb_abi_version()!=1: raise RuntimeError('Bridge ABI mismatch')
    fn('mb_open',[C.POINTER(C.c_uint8),C.c_uint32,Frame,C.POINTER(Triangle),C.c_uint32,Vec,C.c_float]);fn('mb_close',[],None)
    fn('mb_load_scene',[Frame,C.POINTER(Triangle),C.c_uint32,Vec,C.c_float]);fn('mb_copy_atlas',[C.POINTER(C.c_uint8),C.c_uint32]);fn('mb_update',[C.c_float,Input,C.POINTER(Update)]);fn('mb_copy_mesh',[C.POINTER(Vertex),C.c_uint32]);fn('mb_set_metal',[C.c_uint8]);fn('mb_correct',[Vec,C.c_float]);fn('mb_set_water',[C.c_float,C.c_uint8]);
    return lib

def check(rc):
    if rc<0: raise RuntimeError(f'Bridge error {rc}; see README')
    return rc

def trace(lib):
    u=Update(); mesh=(Vertex*3072)()
    for t in range(180):
        inp=Input(0,0,1 if 45<=t<75 else 0, int(80<=t<84), int(t in (125,137,149)),0)
        check(lib.mb_update(1/30,inp,C.byref(u)))
        if t%30==0 or u.event_count:
            s=u.state;print(f'tick={s.tick} pos=({s.position.x:.2f},{s.position.y:.2f},{s.position.z:.2f}) action={s.action:#010x} anim={s.anim_id}:{s.anim_frame} mesh={check(lib.mb_copy_mesh(mesh,3072))} events={[u.events[j].kind for j in range(u.event_count)]}')
    print('Trace finished. Verify position, mesh, jump and action changes; no Warcraft connection.')

def viewer(lib,triangles,spawn,host_path=None):
    import tkinter as tk
    root=tk.Tk();root.title('Mario bridge — local geometry preview (untextured)')
    canvas=tk.Canvas(root,width=960,height=640,bg='#17242d',highlightthickness=0);canvas.pack(fill='both',expand=True)
    host=None
    if host_path:
        import controller as ctrl
        host=ctrl.bind_host(host_path);pad=ctrl.Pad();mapped=ctrl.ClientFrame()
    keys=set();u=Update();mesh=(Vertex*3072)();yaw=0.;metal=False;last=time.monotonic();event='None';closed=False;focused=True;last_action='None';pad_status='Keyboard'
    def press(e):
        nonlocal metal
        key=e.keysym.lower()
        if key=='m' and key not in keys: metal=not metal;check(lib.mb_set_metal(metal))
        if key=='r' and key not in keys: check(lib.mb_correct(spawn,yaw))
        keys.add(key)
    def focus_change(value):
        nonlocal focused
        focused=value;keys.clear()
        if host: host.mc_reset_input();host.mc_stop_vibration()
    root.bind('<KeyPress>',press);root.bind('<KeyRelease>',lambda e:keys.discard(e.keysym.lower()));root.bind('<FocusOut>',lambda e:focus_change(False));root.bind('<FocusIn>',lambda e:focus_change(True))
    def frame():
        nonlocal last,yaw,event,last_action,pad_status
        if closed:return
        now=time.monotonic();dt=min(now-last,.25);last=now
        yaw+=(int('left' in keys)-int('right' in keys))*dt*2
        inp=Input(yaw,int('d' in keys)-int('a' in keys),int('w' in keys)-int('s' in keys),int('space' in keys),int('f' in keys),int('control_l' in keys or 'control_r' in keys))
        if host:
            check(host.mc_poll(C.byref(pad)))
            context=(ctrl.FOCUS|ctrl.ENROLLED|ctrl.APPROVED_MAP|ctrl.CAN_MOVE) if focused else 0
            check(host.mc_map_input(pad,context,dt,yaw,C.byref(mapped)))
            pad_status='XInput connected' if pad.connected else 'Keyboard (XInput disconnected/unavailable)'
            if pad.connected and mapped.active:
                inp=mapped.motion;yaw=inp.camera_yaw
                if mapped.actions:last_action=', '.join(v for k,v in ctrl.ACTIONS.items() if mapped.actions&k)
        if not focused:
            inp=Input(yaw,0,0,0,0,0)
        rc=lib.mb_update(dt,inp,C.byref(u))
        if rc<0: canvas.create_text(480,320,text=f'Simulation stopped: {rc}',fill='white');return
        if u.event_count:event={1:'Punch',2:'Kick',3:'Ground pound'}.get(u.events[u.event_count-1].kind,'Unknown')
        n=lib.mb_copy_mesh(mesh,3072);s=u.state;p=s.position;w=canvas.winfo_width();h=canvas.winfo_height();canvas.delete('all')
        # Orthographic oblique camera; painter-sorted triangles, no texture/depth buffer.
        sy,cy=math.sin(yaw),math.cos(yaw);scale=24
        def proj(v):
            x,y,z=v.x-p.x,v.y-p.y,v.z-p.z
            front=x*cy+y*sy;side=x*sy-y*cy
            return (w/2+side*scale,h*.64-front*scale*.42-z*scale,front-z*.42)
        polys=[]
        for t in triangles:
            q=[proj(v) for v in t.v];polys.append((sum(v[2] for v in q)/3,q,'#425e64','#547378'))
        if n>=0:
            for i in range(0,n,3):
                q=[proj(mesh[i+j].position) for j in range(3)]
                rgb=[int(max(0,min(1,sum(getattr(mesh[i+j],k) for j in range(3))/3))*255) for k in 'rgb'];col='#%02x%02x%02x'%tuple(rgb)
                polys.append((sum(v[2] for v in q)/3,q,col,col))
        for _,q,col,outline in sorted(polys,key=lambda p:p[0],reverse=True): canvas.create_polygon(*(v for pt in q for v in pt[:2]),fill=col,outline=outline)
        canvas.create_text(12,12,anchor='nw',fill='white',text=f'WASD move | Space jump | F attack | Ctrl crouch | ← → camera | M metal | R reset\nTick {s.tick}  |  Action {s.action:#010x}  |  Animation {s.anim_id}:{s.anim_frame}  |  Last hint: {event}\nPosition ({p.x:.2f}, {p.y:.2f}, {p.z:.2f}) | Mesh vertices {max(n,0)} | Local preview only\n{pad_status} | Last controller command: {last_action}')
        root.after(16,frame)
    def close():
        nonlocal closed
        closed=True
        if host:host.mc_stop_vibration()
        root.destroy()
    root.protocol('WM_DELETE_WINDOW',close);root.after(0,frame);root.mainloop()

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('--bridge',required=True,type=Path);a.add_argument('--rom',required=True,type=Path);a.add_argument('--obj',type=Path,default=ROOT/'scenes'/'training_room.obj');a.add_argument('--spawn',nargs=3,type=float,default=[0,0,.2]);a.add_argument('--origin',nargs=3,type=float,default=[0,0,0]);a.add_argument('--scale',type=float,default=50);a.add_argument('--trace',action='store_true');a.add_argument('--controller-host',type=Path,help='Native controller DLL from the same build as bridge');args=a.parse_args()
    data=rom_bytes(args.rom);triangles=load_obj(args.obj);lib=bind(args.bridge);rom=(C.c_uint8*len(data)).from_buffer_copy(data);spawn=Vec(*args.spawn)
    check(lib.mb_open(rom,len(data),Frame(Vec(*args.origin),args.scale),triangles,len(triangles),spawn,0))
    try: trace(lib) if args.trace else viewer(lib,triangles,spawn,args.controller_host)
    finally: lib.mb_close()
if __name__=='__main__':main()
