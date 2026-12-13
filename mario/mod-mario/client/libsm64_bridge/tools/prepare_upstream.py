#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the pinned upstream Mario geometry importer using local source files only."""
import argparse
import importlib.util
import os
from pathlib import Path
from types import SimpleNamespace
from io import BytesIO

PIN = '06ec56df7f951f88da05f468cdcacecba496145a'
BASE = f'https://raw.githubusercontent.com/n64decomp/sm64/{PIN}/actors/mario/'

def read_source(path):
    data = path.read_bytes()
    lines = data.decode("utf-8-sig").strip().splitlines()
    if lines and lines[0] in ("```", "```c", "```cpp"):
        if lines[-1] != "```":
            raise ValueError("Unclosed pasted code fence: " + str(path))
        return ("\n".join(lines[1:-1]) + "\n").encode("utf-8")
    return data

def prepare(root, geo, model):
    root = root.resolve()
    script = root / 'import-mario-geo.py'
    files = {BASE + 'geo.inc.c': read_source(geo), BASE + 'model.inc.c': read_source(model)}
    for url, data in files.items():
        s = data.decode('utf-8')
        marker = 'GeoLayout mario_geo_load_body' if url.endswith('/geo.inc.c') else 'mario_' 
        if marker not in s or '<!DOCTYPE html' in s or '<html' in s[:1000].lower():
            raise ValueError(f'Not the expected raw C source: {url}')
    spec = importlib.util.spec_from_file_location('upstream_importer', script)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    if (module.GEO_URL, module.MODEL_URL) != (BASE+'geo.inc.c', BASE+'model.inc.c'):
        raise ValueError('Unexpected upstream importer revision')
    def local_open(url):
        if url not in files: raise ValueError('Unexpected URL: '+str(url))
        return BytesIO(files[url])
    module.urllib = SimpleNamespace(request=SimpleNamespace(urlopen=local_open))
    cwd = Path.cwd()
    try:
        os.chdir(root)
        module.main()
    finally:
        os.chdir(cwd)
    for name in ('geo.inc.c','geo.inc.h','model.inc.c','model.inc.h'):
        path = root / 'src/decomp/mario' / name
        if not path.is_file() or not path.stat().st_size:
            raise RuntimeError('Missing generated file: '+str(path))
    print('Prepared four upstream geometry files. Run make lib in', root)

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source', type=Path, required=True)
    p.add_argument('--geo', type=Path, required=True)
    p.add_argument('--model', type=Path, required=True)
    a = p.parse_args()
    prepare(a.source, a.geo, a.model)
