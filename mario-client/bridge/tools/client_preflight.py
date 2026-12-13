#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Read-only fingerprint of the supplied WoW executable or generated DLLs."""
import argparse, hashlib, struct
from pathlib import Path
WOW_HASH='aa63a5750d60ef16746c686b3d5e26876d98953eab08b1c026cd0faf78e88cb8'
def inspect(path):
    b=path.read_bytes()
    if len(b)<64 or b[:2]!=b'MZ': raise ValueError('Not an MZ executable')
    off=struct.unpack_from('<I',b,60)[0]
    if off+26>len(b) or b[off:off+4]!=b'PE\0\0': raise ValueError('Invalid PE header')
    machine=struct.unpack_from('<H',b,off+4)[0]; magic=struct.unpack_from('<H',b,off+24)[0]
    if machine!=0x14c or magic!=0x10b: raise ValueError('Must be an x86 PE32 binary')
    return hashlib.sha256(b).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--wow',required=True,type=Path);p.add_argument('--dll',type=Path,action='append',default=[]);a=p.parse_args()
    h=inspect(a.wow);print('WoW SHA256:',h,'x86 PE32')
    if h!=WOW_HASH: raise SystemExit('Different executable from the supplied build; do not reuse future build-specific offsets.')
    for dll in a.dll: print(dll.name,inspect(dll),'x86 PE32')
    print('PASS read-only architecture/fingerprint checks. No hooks or game modifications performed.')
if __name__=='__main__':main()
