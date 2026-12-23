#!/usr/bin/env python3
"""Native Phenom LCD qualification. Must run under agent-storage; no hardware/MCU build."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[2]
def main():
 cache=os.environ.get('AGENT_BUILD_CACHE')
 os.environ['PYTHONDONTWRITEBYTECODE']='1'
 if not cache: raise SystemExit('run through agent-storage --agent ben --project work/phenom-display/firmware')
 out=Path(cache)/'phenom-native';out.mkdir(exist_ok=True)
 cases=['test_phenom_release_marker.py','test_phenom_release_ownership.py','test_phenom_release_selector.py','test_phenom_lcd_strip.py','test_phenom_settings_discovery.py','test_phenom_encoder_step_only.py','test_phenom_lcd_lifecycle.py','test_phenom_home_raster.py','test_phenom_home_runtime.py','test_phenom_settings_sync.py','test_phenom_rotation.py','test_phenom_encoder_owner.py','test_phenom_lcd_detection.py','test_phenom_lcd_wire.py','test_phenom_module_rpc_context.py','test_phenom_lcd_diagnostics.py','test_phenom_lcd_platform.py','test_phenom_lcd_contract.py']
 results=[]
 for test in cases:
  command=[sys.executable,str(ROOT/'tests/ergohaven'/test)]
  result=subprocess.run(command,cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  (out/(test+'.log')).write_text(result.stdout);print(result.stdout,end='')
  results.append({'test':test,'exit':result.returncode})
 for name,sources in [('lcd',['phenom_lcd.c']),('module',['phenom_module.c','phenom_module_storage.c'])]:
  source=ROOT/f'tests/ergohaven/phenom_{name}_native.c'
  binary=out/('current' if name=='lcd' else 'settings')
  command=[os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=all','-I'+str(ROOT/'keyboards/ergohaven/src'),str(source),*[str(ROOT/'keyboards/ergohaven/src'/s) for s in sources],'-o',str(binary)]
  subprocess.run(command,check=True,cwd=ROOT)
  result=subprocess.run([str(binary)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  (out/(name+'-final.log')).write_text(result.stdout);print(result.stdout,end='')
  results.append({'test':source.name,'exit':result.returncode,'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest()})
 files=subprocess.check_output(['git','ls-files','-m','-o','--exclude-standard'],cwd=ROOT,text=True).splitlines()
 hashes={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in files if (ROOT/p).is_file()}
 record={'base':subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip(),'results':results,'files_sha256':hashes}
 (out/'checkpoint.json').write_text(json.dumps(record,indent=2)+'\n')
 print(json.dumps(results,indent=2));print('Evidence:',out)
 return int(any(t['exit'] for t in results))
if __name__=='__main__':sys.exit(main())
