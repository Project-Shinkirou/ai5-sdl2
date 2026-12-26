"""Copy only the non-system PE import closure of this candidate."""
from pathlib import Path
import os,sys,pefile,shutil
out=Path('.local/win')
roots=[Path('.local/ucrt64/bin'), Path(sys.argv[1])/'bin', *map(Path, sys.argv[2:]), Path(shutil.which('gcc')).parent]
system=Path(os.environ['WINDIR'])/'System32'
worker = out / 'ai5.exe'
if not worker.is_file():
    raise FileNotFoundError(worker)
queue = [worker]
# SDL2-compat loads SDL3 at runtime. Classic SDL2 does not need it.
names = ['SDL3.dll'] if (roots[0] / 'SDL3.dll').exists() else []
seen=set()
while queue or names:
    if queue:
        dll=queue.pop()
        with pefile.PE(str(dll),fast_load=True) as pe:
            if pe.FILE_HEADER.Machine != 0x8664:
                raise RuntimeError(f"Not an x64 binary: {dll}")
            pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_IMPORT']])
            names.extend(d.dll.decode() for d in pe.DIRECTORY_ENTRY_IMPORT)
    if not names: continue
    name=names.pop()
    if name.lower() in seen or name.lower().startswith(('api-ms','ext-ms')):continue
    seen.add(name.lower())
    if Path(name).name != name:raise ValueError(name)
    for root in roots:
        if (root/name).is_file():
            shutil.copy2(root/name,out/name)
            queue.append(out/name)
            break
    else:
        if not (system/name).exists(): raise RuntimeError('missing '+name)
shutil.copytree('fonts',out/'fonts',dirs_exist_ok=True)
shutil.copy2('LICENSE',out/'LICENSE')
print('PE graph',len(seen))
