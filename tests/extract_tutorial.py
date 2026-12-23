#!/usr/bin/env python3
"""Writes every complete listing of the tutorial ("// step N...") to <out>/stepN/main.c."""
import re, sys
from pathlib import Path
blocks = re.findall(r'^```c\n(// step (\d+).*?)^```', Path(sys.argv[1]).read_text(), re.M | re.S)
assert blocks, 'the tutorial has no listings'
for code, n in blocks:
    d = Path(sys.argv[2]) / f'step{n}'
    d.mkdir(parents=True, exist_ok=True)
    (d / 'main.c').write_text(code)
