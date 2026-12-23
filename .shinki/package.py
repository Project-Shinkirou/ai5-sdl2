from pathlib import Path
import json,hashlib,sys,zipfile
folder=Path(sys.argv[1])
target,library=sys.argv[2:4]
runtime=json.loads(Path('.shinki/runtime.json').read_text())
runtime['target']=target
files=[p for p in sorted(folder.rglob('*')) if p.is_file() and p.name!='core.json']
assert folder/library in files
manifest=dict(schema="shinki.emu.core_package.v2",plugin_id="ai5-sdl2",version="0.1.0",
              abi="shinki.emu.native.c.v4",library=library,runtime=runtime,
              files=[dict(path=p.relative_to(folder).as_posix(),sha256=hashlib.sha256(p.read_bytes()).hexdigest()) for p in files])
out=folder/'core.json'
out.write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf8')
with zipfile.ZipFile(folder.parent/(folder.name+".zip"),"w",zipfile.ZIP_DEFLATED) as z:
    for p in [out,*files]:z.write(p,p.relative_to(folder))
