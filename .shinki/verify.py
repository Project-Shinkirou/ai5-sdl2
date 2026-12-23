"""Verify staged ZIP layout and every core.json payload hash."""
import hashlib,json,sys,zipfile
from pathlib import Path
for arg in sys.argv[1:]:
 p=Path(arg)
 with zipfile.ZipFile(p) as z:
  m=json.loads(z.read('core.json'))
  assert m['schema']=='shinki.emu.core_package.v2'
  assert m['abi']=='shinki.emu.native.c.v4'
  assert m['plugin_id']=='ai5-sdl2'
  assert m['runtime']['implementations']==[{'plugin_id':'ai5-sdl2','family_id':'ai5win'}]
  records={f['path']:f['sha256'] for f in m['files']}
  assert len(records)==len(z.namelist())-1==len(m['files'])
  assert set(z.namelist())==set(records)|{'core.json'}
  assert m['library'] in records
  target=m['runtime']['target']
  assert ('ai5.exe' if 'windows' in target else 'libai5_runtime.so' if 'android' in target else 'ai5') in records
  for path,expected in records.items():
   assert hashlib.sha256(z.read(path)).hexdigest()==expected,path
 print(p.name,len(records),hashlib.sha256(p.read_bytes()).hexdigest())
