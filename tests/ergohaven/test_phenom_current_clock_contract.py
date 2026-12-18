#!/usr/bin/env python3
"""Check Phenom builds select the production SM62 Clock scene, not an archived copy."""
from pathlib import Path

root = Path(__file__).resolve().parents[2] / 'keyboards/ergohaven'
for model in ('phenom', 'phenom_mini', 'phenom_micro'):
    rules = (root / model / 'rev1/rules.mk').read_text()
    for line in rules.splitlines():
        if line.startswith('include keyboards/ergohaven/src/phenom_sm62/'):
            rules += (root.parents[1] / line.split(maxsplit=1)[1]).read_text()
    if 'keyboards/ergohaven/sm62/screen_clock.c' not in rules:
        raise SystemExit(f'{model}: active rules do not link current SM62 Clock')
if (root / 'src/phenom_sm62/screen_clock.c').exists():
    raise SystemExit('Phenom has a forked Clock scene')
print('PASS: all Phenom variants link the current SM62 Clock and its assets')
