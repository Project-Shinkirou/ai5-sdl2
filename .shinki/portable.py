"""Link the original player with a target-specific, static dependency prefix.
Run from the repository root. The caller owns the shared native build lock.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,zipfile

parser=argparse.ArgumentParser()
parser.add_argument("platform",choices=["web","android"])
parser.add_argument("--prefix",required=True,type=Path)
parser.add_argument("--kit",type=Path,default=Path(".local"))
parser.add_argument("--extra-archive",type=Path,action="append",default=[])
args=parser.parse_args()
web=args.platform=="web"
src=args.kit/"Source"
abi=src/"FamilyApi/shinki-emu-abi/include"
browser=src/"SDK/shinki-emu-browser"
prefix=args.prefix.resolve()
root=Path('.local')/('build-'+args.platform)
root.mkdir(parents=True,exist_ok=True)
libs=['SDL2_ttf','SDL2','avformat','avcodec','swscale','swresample','avutil','sndfile','png16','freetype','z']
archives=[prefix/'lib'/('lib'+lib+'.a') for lib in libs]+args.extra_archive
missing=[str(p) for p in archives if not p.is_file()]
if missing:raise SystemExit("Required target archives absent:\n"+'\n'.join(missing))
def run(*cmd):
    subprocess.run([str(c) for c in cmd],check=True)
run("python",".shinki/profiles.py")
base=Path('subprojects/libai5')
dep=[base/f for f in re.findall("'([^']+\\.c)'",(base/'meson.build').read_text())]
player=[Path(f) for f in re.findall("'(src/[^']+\\.c)'",Path("meson.build").read_text()) if f!='src/audio_sdl_mixer.c']
player.append(Path('.shinki/hooks.c'))
if web:
    cc,cxx="emcc","em++"
    options=['-fwasm-exceptions']
    player.append(Path('web/fiber.c'))
else:
    ndk=Path(os.environ['ANDROID_NDK_HOME'])/'toolchains/llvm/prebuilt/windows-x86_64/bin'
    cc,cxx=ndk/'clang.exe',ndk/'clang++.exe'
    options=['--target=aarch64-linux-android28','-fPIC']
commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip()
(root/'include').mkdir(exist_ok=True)
(root/'version.h').write_text('#define AI5_SDL2_VERSION "'+commit[:12]+'"\n')
includes=['-I'+str(p) for p in [root/'include',prefix/'include/SDL2',prefix/'include',
            Path('include'),base/'include',base/'nulib/include',abi,Path('.local')]]
objects=[]
for f in dep+player:
    output=root/(f.as_posix().replace('/','_')+'.o')
    flags=['-DSHINKI_WORKER','-DHAVE_FFMPEG','-DSDL_MAIN_HANDLED','-include','.shinki/hooks.h'] if f in player else []
    if web:flags.append('-Dexit=ai5_worker_exit')
    else:flags+=['-DAI5_ANDROID_DSO','-include','.shinki/android/io.h',
                '-DEMBED_TAHOMA','-DEMBED_DOTGOTHIC','-DEMBED_KOSUGI','-DEMBED_NOTO']
    run(cc,*options,'-O1','-std=gnu11','-D_DEFAULT_SOURCE',*includes,*flags,'-c',f,'-o',output)
    objects.append(output)
link=archives if web else ['-Wl,--start-group',*archives,'-Wl,--end-group']
glue=[cxx,*options,'-std=c++17','-O1',*includes,'.shinki/core.cpp']
if not web:
    run(*glue,'-shared','-static-libstdc++','-fvisibility=hidden','-Wl,--no-undefined',
        '-ldl','-landroid','-o',root/'libshinki_emu_ai5_sdl2.so')
    run(cc,*options,*includes,'-c','.shinki/android/runtime.c','-o',root/'runtime.o')
    run(cc,*options,'-c','.shinki/android/fonts.S','-o',root/'fonts.o')
    run(cxx,*options,'-shared',*objects,root/'runtime.o',root/'fonts.o',*link,
        '-static-libstdc++','-landroid','-llog','-ldl','-lm','-Wl,--no-undefined',
        '-Wl,--version-script=.shinki/android/runtime.map','-Wl,-Bsymbolic',
        '-o',root/'libai5_runtime.so')
    stage=root/'android'
    stage.mkdir(exist_ok=True)
    for name in ('libshinki_emu_ai5_sdl2.so','libai5_runtime.so'):
        shutil.copyfile(root/name,stage/name)
    run('python','.shinki/package.py',stage,'aarch64-linux-android','libshinki_emu_ai5_sdl2.so')
    raise SystemExit(0)
run(*glue,browser/'session.cpp',*objects,*link,'--no-entry','-sASYNCIFY=1',
    '-sSTACK_SIZE=8388608','-sINITIAL_MEMORY=100663296','-sALLOW_MEMORY_GROWTH=1',
    '-sMODULARIZE=1','-sEXPORT_ES6=1','-sEXPORT_NAME=createCore',
    '-sFORCE_FILESYSTEM=1','-sEXPORTED_RUNTIME_METHODS=FS,HEAPU8,UTF8ToString',
    '-sEXPORTED_FUNCTIONS=_malloc,_free,_shinki_emu_query','--embed-file','fonts@/fonts',
    '-o',root/'core.mjs')
spec=json.loads(Path('web/web.json').read_bytes())
runtime=json.loads(Path('.shinki/runtime.json').read_bytes())
runtime['target']=spec['target']
glue=(root/'core.mjs').read_text(encoding='utf8').replace('export default createCore;','')
payload={name:Path('web',name).read_bytes() for name in ('web.json','adapter.js')}
payload['source-commit.txt']=commit.encode()
payload['LICENSE']=Path('LICENSE').read_bytes()
payload['bindings.js']='\n'.join([glue,*[(browser/name).read_text(encoding='utf8')
        for name in ('bindings.js','portable.js')]]).encode()
payload['shinki_emu_core.wasm']=(root/'core.wasm').read_bytes()
if not payload['shinki_emu_core.wasm'].startswith(b'\0asm\1\0\0\0'):raise ValueError('Invalid wasm')
manifest=dict(schema='shinki.emu.core_package.v2',plugin_id=spec['plugin_id'],
    version=spec['version'],abi='shinki.emu.native.c.v4',library='shinki_emu_core.wasm',
    runtime=runtime,files=[dict(path=k,sha256=hashlib.sha256(v).hexdigest()) for k,v in sorted(payload.items())])
payload['core.json']=json.dumps(manifest,indent=2).encode()
out=Path('web/out')
out.mkdir(exist_ok=True)
(out/'core.js').write_bytes(payload['bindings.js'])
(out/'core_bg.wasm').write_bytes(payload['shinki_emu_core.wasm'])
run('node','--input-type=module','-e',
    "import fs from 'node:fs';const m=await import('data:text/javascript;base64,'+fs.readFileSync('web/out/core.js').toString('base64'));const e=await m.default({module_or_path:fs.readFileSync('web/out/core_bg.wasm')});const p=e.malloc(4);if(e.shinki_emu_query(4,p)||!new DataView(m.instance().HEAPU8.buffer).getUint32(p,true))throw Error('query');e.free(p)")
with zipfile.ZipFile(root/'ai5-sdl2-web.zip','w',zipfile.ZIP_STORED) as z:
    for k,data in payload.items():z.writestr(k,data)
