# SPDX-License-Identifier: GPL-2.0-or-later
"""ctypes wrapper for the native controller host, shared with the local preview."""
import ctypes as C
import os
from pathlib import Path
from preview import Input, Update
class Pad(C.Structure):
    _fields_=[('lx',C.c_int16),('ly',C.c_int16),('rx',C.c_int16),('ry',C.c_int16),('buttons',C.c_uint16),('lt',C.c_uint8),('rt',C.c_uint8),('connected',C.c_uint8),('reserved',C.c_uint8)]
class Config(C.Structure):
    _fields_=[('left_deadzone',C.c_float),('right_deadzone',C.c_float),('yaw_speed',C.c_float),('pitch_speed',C.c_float),('trigger_threshold',C.c_uint8),('controller_index',C.c_uint8),('reserved',C.c_uint8*2)]
class ClientFrame(C.Structure):
    _fields_=[('motion',Input),('yaw_delta',C.c_float),('pitch_delta',C.c_float),('actions',C.c_uint32),('active',C.c_uint8),('connected',C.c_uint8),('reserved',C.c_uint8*2)]
FOCUS,ENROLLED,APPROVED_MAP,CAN_MOVE,MENU=1,2,4,8,16
A,B,X,Y=0x1000,0x2000,0x4000,0x8000
ACTIONS={1:'Interact',2:'Power-up',4:'Secondary',8:'Previous target',16:'Next target',32:'D-pad up',64:'D-pad down',128:'D-pad left',256:'D-pad right',512:'Map',1024:'Game menu',2048:'Confirm',4096:'Cancel'}
def bind_host(path):
    path=Path(path).resolve(); handle=os.add_dll_directory(str(path.parent)) if os.name=='nt' else None
    lib=C.CDLL(str(path));lib._dll_directory_handle=handle
    def bind(n,args,ret=C.c_int):
        f=getattr(lib,n);f.argtypes=args;f.restype=ret
    bind('mc_abi_version',[],C.c_uint32)
    if lib.mc_abi_version()!=1:raise RuntimeError('Client host ABI mismatch')
    bind('mc_configure',[Config]);bind('mc_reset_input',[],None);bind('mc_poll',[C.POINTER(Pad)]);bind('mc_map_input',[Pad,C.c_uint32,C.c_float,C.c_float,C.POINTER(ClientFrame)]);bind('mc_tick',[Pad,C.c_uint32,C.c_float,C.c_float,C.POINTER(ClientFrame),C.POINTER(Update)]);bind('mc_vibrate',[C.c_uint16,C.c_uint16,C.c_uint32]);bind('mc_stop_vibration',[],None)
    return lib
