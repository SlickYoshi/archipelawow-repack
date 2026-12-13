#!/usr/bin/env python3
"""Append generated equipment entries to a local 3.3.5a Item.dbc without modifying source."""
import argparse, struct
from pathlib import Path
from build_mario_gear import rows
HEADER=struct.Struct('<4s4I'); REC=struct.Struct('<IIIiiIII')
def build(data):
    if len(data)<HEADER.size:raise ValueError('Truncated Item.dbc')
    magic,count,fields,width,strings=HEADER.unpack_from(data)
    if (magic,fields,width)!=(b'WDBC',8,32) or len(data)!=20+count*width+strings:raise ValueError('Expected 3.3.5a Item.dbc (8 fields, 32 bytes)')
    end=20+count*width;old=data[20:end];ids={REC.unpack_from(old,i*width)[0] for i in range(count)};new=list(rows()); collisions=ids.intersection(r['entry'] for r in new)
    if collisions:raise ValueError(f'Custom item IDs already present: {min(collisions)}; start from unmodified DBC or nonconflicting base.')
    displays={REC.unpack_from(old,i*width)[5] for i in range(count)}
    missing={r['display'] for r in new}-displays
    if missing:raise ValueError(f'Local client lacks expected display references: {sorted(missing)}')
    payload=b''.join(REC.pack(r['entry'],r['cls'],r['sub'],-1,0,r['display'],r['inv'],0) for r in new)
    return HEADER.pack(magic,count+len(new),fields,width,strings)+old+payload+data[end:]
def main():
    p=argparse.ArgumentParser();p.add_argument('--source',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    if a.source.resolve()==a.out.resolve():p.error('Source and output must be different files')
    if a.out.exists():p.error('Output exists; use a fresh path')
    data=build(a.source.read_bytes());a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_bytes(data);print(f'Wrote {a.out} ({len(list(rows()))} new records)')
if __name__=='__main__':main()
