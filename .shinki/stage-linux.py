"""Relink the local Meson worker with the sibling SDL_ttf library."""
from pathlib import Path
import subprocess,shlex,shutil
build=Path('.local/native')
out=Path('.local/linux')
out.mkdir(exist_ok=True)
cmd=shlex.split(subprocess.check_output(['ninja','-C',str(build),'-t','commands','ai5'],text=True).splitlines()[-1])
assert cmd[cmd.index('-o')+1]=='ai5'
cmd[cmd.index('-o')+1]=str((out/'ai5').absolute())
cmd=[a for a in cmd if not a.startswith('-Wl,-rpath,')]
subprocess.run(cmd+['-Wl,-rpath,$ORIGIN'],cwd=build,check=True)
shutil.copy2('.local/usr/lib/libSDL2_ttf-2.0.so.0',out)
shutil.copytree('fonts',out/'fonts',dirs_exist_ok=True)
shutil.copy2('LICENSE',out)
shutil.copy2('.local/package/libshinki_emu_ai5_sdl2.so',out)
