"""Generate a two-job MinGW worker build using upstream Meson source lists."""
from pathlib import Path
import re,sys
av=Path(sys.argv[1]).as_posix()
base=Path("subprojects/libai5")
dep=re.findall("'([^']+\\.c)'",(base/"meson.build").read_text())
src=re.findall("'(src/[^']+\\.c)'",Path("meson.build").read_text())
src.remove('src/audio_sdl_mixer.c')
src.append('.shinki/hooks.c')
Path('.local/obj').mkdir(exist_ok=True)
Path('.local/version.h').write_text('#define AI5_SDL2_VERSION "5530d04-shinki"\n')
obj=[]
flags=f'-std=gnu11 -O0 -D_DEFAULT_SOURCE -I.local/obj -I.local -Iinclude -I{base}/include -I{base}/nulib/include -I.local/ucrt64/include/SDL2 -I.local/ucrt64/include -I"{av}/include"'
libs=' '.join(f'"{av}/lib/{lib}.lib"' for lib in ['avcodec','avformat','avutil','swscale'])
with open('.local/windows.ninja','w',newline='\n') as out:
 print(f'''builddir = .local/obj
rule compile
  command = gcc {flags} $extra -MMD -MF $out.d -c $in -o $out
  deps = gcc
  depfile = $out.d
rule link
  command = gcc -static-libgcc $in -L.local/ucrt64/lib -lSDL2 -lSDL2_ttf -lpng16 -lsndfile {libs} -o $out''',file=out)
 for name in [f'{base}/{f}' for f in dep]+src:
  target='.local/obj/'+name.replace('/','_')+'.o'
  obj.append(target)
  print(f'build {target}: compile {name}',file=out)
  if name in src:print('  extra = -DSDL_MAIN_HANDLED -DSHINKI_WORKER -DHAVE_FFMPEG -include .shinki/hooks.h',file=out)
 print('build .local/win/ai5.exe: link',' '.join(obj),file=out)
