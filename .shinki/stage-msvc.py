"""Stage the separately built x64 player. Never import its MinGW CRT into Manager."""
import hashlib,json,shutil
from pathlib import Path
src=Path('.local/win')
dst=Path('.local/msvc')
old=json.loads((src/'core.json').read_bytes())
assert (dst/old['library']).read_bytes() != (src/old['library']).read_bytes()
assert any(x['path']=='ai5.exe' for x in old['files'])
for record in old['files']:
    name=record['path']
    if name==old['library']:continue
    file=src/name
    assert file.resolve().is_relative_to(src.resolve())
    assert hashlib.sha256(file.read_bytes()).hexdigest()==record['sha256'],name
    (dst/name).parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(file,dst/name)
