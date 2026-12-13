#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Prepare, compile and smoke-test locally supplied libsm64 (GNU make + CMake)."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
from prepare_upstream import prepare

ROOT=Path(__file__).resolve().parent.parent

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('source','geo','model','rom'):
        p.add_argument('--'+n,required=True,type=Path)
    p.add_argument('--build',type=Path,default=ROOT/'build-real')
    p.add_argument('--make',default='make')
    p.add_argument('--generator',default='MinGW Makefiles' if os.name=='nt' else 'Unix Makefiles')
    p.add_argument('--jobs',type=int,default=4)
    a=p.parse_args(); source=a.source.resolve(); build=a.build.resolve()
    def run(args,cwd=None): subprocess.run([str(x) for x in args],cwd=cwd,check=True)
    prepare(source,a.geo.resolve(),a.model.resolve())
    run([a.make,'-j'+str(max(1,a.jobs)),'lib'],source)
    name='sm64.dll' if os.name=='nt' else ('libsm64.dylib' if sys.platform=='darwin' else 'libsm64.so')
    native=source/'dist'/name
    run(['cmake','-S',ROOT,'-B',build,'-G',a.generator,'-DMB_BUILD_REAL=ON','-DMB_BUILD_TESTS=OFF','-DSM64_INCLUDE_DIR='+str(source/'dist/include'),'-DSM64_LIBRARY='+str(native)])
    run(['cmake','--build',build,'--parallel',str(max(1,a.jobs))])
    candidates=[build/x for x in ('libmario_bridge.dll','mario_bridge.dll','libmario_bridge.so','libmario_bridge.dylib') if (build/x).is_file()]
    if len(candidates)!=1: raise RuntimeError('Expected one bridge library in '+str(build))
    bridge=candidates[0]
    if os.name=='nt':
        import shutil
        shutil.copy2(native,bridge.parent/native.name)
    run([sys.executable,ROOT/'tests/test_real.py','--bridge',bridge,'--rom',a.rom.resolve()])
    hosts=[build/x for x in ('libmario_client_host.dll','mario_client_host.dll','libmario_client_host.so','libmario_client_host.dylib') if (build/x).is_file()]
    if len(hosts)!=1: raise RuntimeError('Expected one native controller host library')
    host=hosts[0]
    run([sys.executable,ROOT/'tests/test_client_real.py','--bridge',bridge,'--host',host,'--rom',a.rom.resolve()])
    print('Local build:',bridge,host)
    print('Preview:',sys.executable,ROOT/'tools/preview.py','--bridge',bridge,'--rom',a.rom.resolve(),'--controller-host',host)
if __name__=='__main__':main()
