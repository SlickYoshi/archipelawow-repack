# Test double only: no real ROM or game assets are loaded.
import ctypes as C
from pathlib import Path
import sys
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import preview as p
lib=p.bind(Path(sys.argv[1]));t=p.load_obj(p.ROOT/'scenes'/'training_room.obj');assert len(t)==8
with tempfile.TemporaryDirectory() as d:
    file=Path(d)/'bad.z64';file.write_bytes(b'bad')
    try:p.rom_bytes(file)
    except ValueError:pass
    else:raise AssertionError('bad ROM accepted')
    file=Path(d)/'bad.obj';file.write_text('v 0 0 0\nf 0 1 2\n')
    try:p.load_obj(file)
    except ValueError:pass
    else:raise AssertionError('bad OBJ accepted')
rom=(C.c_uint8*8388608)();rom[:4]=(0x80,0x37,0x12,0x40)
assert lib.mb_open(rom,len(rom),p.Frame(p.Vec(0,0,0),50),t,len(t),p.Vec(0,0,.2),0)==0
try:
    u=p.Update();assert lib.mb_update(1/30,p.Input(0,0,1,0,1,0),C.byref(u))==0
    assert u.steps==1 and u.event_count==1 and u.events[0].kind==1
    mesh=(p.Vertex*3072)();assert lib.mb_copy_mesh(mesh,3072)==3 and abs(mesh[0].position.x-.2)<.001
finally:lib.mb_close()
print('Python ctypes ABI, OBJ loader and ROM rejection passed (mock only)')
