"""Compile target objects against target system headers and vendor API declarations.
No host import library is used. This is not a complete media link."""
import os,sys,subprocess,shutil,concurrent.futures,re
from pathlib import Path
out=Path('.local/portable')
out.mkdir(exist_ok=True)
ndk=Path(os.environ["ANDROID_NDK_HOME"])/"toolchains/llvm/prebuilt/windows-x86_64/bin"
llvm=Path(os.environ["EMSDK"])/"upstream/bin"
api=out/'api'
api.mkdir(exist_ok=True)
for name in ('png.h','pnglibconf.h','pngconf.h','sndfile.h'):
    shutil.copyfile(Path('.local/ucrt64/include')/name,api/name)
for name in ('libavformat','libavcodec','libavutil','libswscale'):
    shutil.copytree(Path(sys.argv[1])/name,api/name,dirs_exist_ok=True)
(out/'version.h').write_text('#define AI5_SDL2_VERSION "5530d04-port"\n')
cpp=['-std=c++17','-I.local','-I.local/Source/FamilyApi/shinki-emu-abi/include']
inc=['-I.local/portable/api','-I.local/ucrt64/include/SDL2','-Iinclude','-Isubprojects/libai5/include','-Isubprojects/libai5/nulib/include']
files=['src/main.c','src/vm.c','src/audio_mixer.c','src/movie.c','src/text.c','src/asset.c','.shinki/hooks.c','subprojects/libai5/src/arc/open.c','subprojects/libai5/src/mes/parse.c','subprojects/libai5/src/cg/png.c']
def obj(pair):
    arch,file=pair
    web=arch=='web'
    flags=['--target=wasm32-unknown-emscripten','--sysroot=.local/emcache/sysroot','-fwasm-exceptions'] if web else ['--target=aarch64-linux-android28','-fPIC']
    if file.endswith('.cpp'):
        flags=['-fwasm-exceptions',*cpp]
    else:
        flags+=inc+['-std=gnu11','-D_DEFAULT_SOURCE','-DSDL_MAIN_HANDLED']
        if web:flags+=['-Dexit=ai5_worker_exit']
        if not web:
            flags+=['-DAI5_ANDROID_DSO','-include','.shinki/android/io.h',
                    '-DEMBED_TAHOMA','-DEMBED_DOTGOTHIC','-DEMBED_KOSUGI','-DEMBED_NOTO']
        if file.startswith('src/') or file.startswith('.shinki/'):
            flags+=['-include','.shinki/hooks.h','-DSHINKI_WORKER','-DHAVE_FFMPEG']
    dst=out/(('web' if web else 'mobile')+'-'+Path(file).stem+'.o')
    cmd=['em++.exe' if file.endswith('.cpp') else str((llvm if web else ndk)/'clang.exe'),*flags,'-c',file,'-o',str(dst)]
    r=subprocess.run(cmd,capture_output=True)
    (dst.with_suffix('.log')).write_bytes(r.stderr)
    print(arch,file,r.returncode,flush=True)
    return r.returncode
jobs=[(a,f) for a in ('web','android') for f in files]
jobs.extend([('web','web/fiber.c'),('web','.shinki/core.cpp'),('web','.local/Source/SDK/shinki-emu-browser/session.cpp')])
jobs.extend(('android',f) for f in ['src/ini.c','src/gfx.c','src/cursor.c','src/debug.c',
    'subprojects/libai5/nulib/src/file.c','subprojects/libai5/nulib/src/system.c'])
if '--android-only' in sys.argv:jobs=[j for j in jobs if j[0]=='android']
if "--incremental" in sys.argv:
    jobs=[j for j in jobs if j[1] in ('src/text.c','.shinki/hooks.c','web/fiber.c')]
if "--cpp-only" in sys.argv: jobs=[j for j in jobs if j[1].endswith(".cpp")]
with concurrent.futures.ThreadPoolExecutor(2) as pool:
    errors=sum(pool.map(obj,jobs))
if errors:sys.exit(1)
if '--android-only' not in sys.argv:
    objects=sorted(out.glob('web-*.o'))
    assert len(objects)==13
    subprocess.run([llvm/'wasm-ld.exe','-r',*objects,'-o',out/'ai5-web-partial.o'],check=True)
if '--cpp-only' not in sys.argv:
    for name in ('runtime.c','fonts.S'):
        subprocess.run([ndk/'clang.exe','--target=aarch64-linux-android28','-fPIC',*inc,
                        '-c','.shinki/android/'+name,'-o',out/('mobile-'+name+'.o')],check=True)
    objects=sorted(out.glob('mobile-*.o'))
    assert len(objects)==18
    subprocess.run([ndk/'ld.lld.exe','-r',*objects,'-o',out/'ai5-android-runtime-partial.o'],check=True)
