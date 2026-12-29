#!/usr/bin/env python3
"""Advertised fields and legacy EEPROM/matrix/handedness preservation gates."""
import json
import re
from pathlib import Path
import subprocess
import unittest
ROOT=Path(__file__).resolve().parents[2]
BASE='a0088df58645870cc4dcd85bbd1d667141ccc847'

def config_defines(board):
 defines = subprocess.check_output(['cpp','-x','c','-undef','-dM','-include',str(board/'config.h'),'-'],input='',text=True)
 return '\n'.join(line.rstrip() for line in defines.splitlines())

class Contract(unittest.TestCase):
 def test_fields_and_legacy_layout(self):
  fragment=(ROOT/'keyboards/ergohaven/src/json/settings_phenom_modules_invert_axes.json').read_text()
  sections=json.loads('['+fragment+']')
  fields={f['qsid']:f for s in sections for f in s['fields']}
  for i in range(442,448): self.assertIn(i,fields)
  for i in (372,373):self.assertEqual(fields[i]['variants'],['Encoder','Trackball','Touchpad'])
  for i in (442,443,444,445):self.assertEqual(fields[i]['width'],1)
  for i in (442,443):self.assertEqual((fields[i]['min'],fields[i]['max']),(0,100))
  for i in (444,445):self.assertEqual((fields[i]['min'],fields[i]['max']),(0,60))
  shared='keyboards/ergohaven/config.h'
  old=subprocess.check_output(['git','show',BASE+':'+shared],cwd=ROOT,text=True)
  new=(ROOT/shared).read_text()
  for line in old.splitlines():
   if re.match(r'#define (?:KB_SETTINGS_\w+_(?:SIZE|OFFSET)|EECONFIG_KB_DATA_SIZE|LAYER_LABEL_SIZE|WEAR_LEVELING_BACKING_SIZE)\b',line): self.assertIn(line,new)
  registry=(ROOT/'keyboards/ergohaven/src/eh_settings.c').read_text()
  for i in range(442,448): self.assertIn(f'DECLARE_SETTING({i}, phenom_module_option_get, phenom_module_option_set)',registry)
  for variant in ('phenom','phenom_mini','phenom_micro'):
   prefix=f'keyboards/ergohaven/{variant}/rev1/'
   config=config_defines(ROOT/prefix).splitlines()
   original=subprocess.check_output(['git','show',BASE+':'+prefix+'config.h'],cwd=ROOT,text=True)
   for line in original.splitlines():
    if re.match(r'#define (?:BOOTMAGIC_|SPLIT_HAND_PIN|SERIAL_|ENCODER_|WS2812_|PMW3610_|I2C|AZOTEQ_|VIA_EEPROM_)',line): self.assertIn(' '.join(line.split()),config)
   self.assertIn('#define SPI_MISO_PIN NO_PIN',config)
   rules=(ROOT/(prefix+'rules.mk')).read_text()
   self.assertIn('include keyboards/ergohaven/src/phenom_sm62/rules.mk', rules)
   rules+=(ROOT/'keyboards/ergohaven/src/phenom_sm62/rules.mk').read_text()
   for name in ('phenom_lcd.c','phenom_module_storage.c','phenom_module_flash.c','phenom_lcd_platform.c','phenom_lcd_runtime.c'):
    self.assertIn(name,rules)
   self.assertIn('phenom_module_storage_bounds.ld',rules)
   self.assertIn('phenom_pointing.c',rules)
   pointing=(ROOT/'keyboards/ergohaven/src/phenom_pointing.c').read_text()
   self.assertIn('phenom_lcd_runtime_task();',pointing)
   self.assertIn('phenom_lcd_runtime_init();',pointing)
  print('PASS: all eight advertised u8 fields, all3 wiring/hooks, unchanged legacy EEPROM definitions/connector/handedness/encoder/RGB values')
if __name__=='__main__':unittest.main()
