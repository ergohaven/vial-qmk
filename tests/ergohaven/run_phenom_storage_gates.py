"""Run the actual portable Phenom journal and linker guard; managed outputs only."""
from pathlib import Path
import hashlib
import json
import os
import subprocess

root=Path.cwd()
out=Path(os.environ['AGENT_BUILD_CACHE'])/'phenom-storage'
out.mkdir(exist_ok=True)
src=root/'keyboards/ergohaven/src'
files=[src/'phenom_module_storage.c',src/'phenom_module_storage.h',src/'phenom_module_storage_bounds.ld',root/'tests/ergohaven/phenom_module_storage_native.c']
before={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
commands=[]
def run(args, expected=0, data=None):
    p=subprocess.run(args,input=data,capture_output=True,text=True)
    commands.append(dict(command=args,exit=p.returncode,stdout=p.stdout,stderr=p.stderr,expected=expected))
    print(p.stdout+p.stderr,flush=True)
    if (expected==0 and p.returncode!=0) or (expected!=0 and p.returncode==0):
        raise RuntimeError('Gate outcome differed from expected')
    return p
run(['gcc','-O2','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all','-I'+str(src),str(files[3]),str(files[0]),'-o',str(out/'current')])
run([str(out/'current')])
run(['gcc','-x','c','-c','-o',str(out/'bounds-input.o'),'-'],data='int storage_bounds_probe;\n')
base=['ld','-r','-T',str(files[2])]
run(base+['--defsym=__flash_binary_end=0x101FA000','-o',str(out/'bounds-ok.o'),str(out/'bounds-input.o')])
bad=run(base+['--defsym=__flash_binary_end=0x101FA001','-o',str(out/'bounds-rejected.o'),str(out/'bounds-input.o')],expected=1)
if 'overlaps firmware' not in bad.stderr:
    raise RuntimeError('Linker refusal was unrelated to the intended bound')
after={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
if before!=after:
    raise RuntimeError('Storage source changed during verification')
result=dict(passed=True,commands=commands,source_sha256=after,executable_sha256=hashlib.sha256((out/'current').read_bytes()).hexdigest(),limits=['Portable production C with modeled NOR callbacks; not physical power-loss certification','Host linker assertion control, not an ARM firmware build','Platform flash/interrupt/thread binding still requires integration review','Torn very first write without a valid prior record refuses further saves rather than silently erasing potentially damaged settings'])
(out/'result.json').write_text(json.dumps(result,indent=2))
print(json.dumps({k:v for k,v in result.items() if k!='commands'},indent=2))
