"""Private package + Worker discovery. No synthetic game, VM or audio device."""
import hashlib, json, os, subprocess, sys, zipfile
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path.cwd()
web = root/'.local/manager/Platforms/Web'
sys.path.insert(0, str(web))
import web as manager

def digest(data):
    return hashlib.sha256(data).hexdigest()

subprocess.run(['git','diff','--exit-code','HEAD'], check=True)
out = root/'.local/web-private'
out.mkdir(exist_ok=True)
entry = manager.package_core(root, root/'web/web.json', root/'web/out', out, 'https://localhost')
archive = out/'v2/ai5-sdl2-web.zip'
assert digest(archive.read_bytes()) == entry['sha256']
with zipfile.ZipFile(archive) as z:
    m = json.loads(z.read('core.json'))
    assert m['schema']=='shinki.emu.core_package.v2' and m['abi']=='shinki.emu.native.c.v4'
    assert m['runtime']['target']=='wasm32-unknown-emscripten'
    assert m['runtime']['implementations']==[dict(plugin_id='ai5-sdl2',family_id='ai5win')]
    assert m['library']=='shinki_emu_core.wasm'
    assert all(digest(z.read(i['path']))==i['sha256'] for i in m['files'])
    assert all(i.compress_type==0 for i in z.infolist())
    for notice in (root/'fonts').glob('*.license'):
        assert z.read('licenses/'+notice.name)==notice.read_bytes()
    for name in ['adapter.js','bindings.js','shinki_emu_core.wasm','web.json']:
        (out/name).write_bytes(z.read(name))
    (out/'core.json').write_bytes(z.read('core.json'))
(out/'core-loader.js').write_bytes((web/'core-loader.js').read_bytes())
(out/'index.html').write_text('<!doctype html><title>Local ABI check</title>')
(out/'worker.js').write_text("""
import {instantiate} from './core-loader.js'
async function bytes(name){return new Uint8Array(await (await fetch(name)).arrayBuffer())}
try {
 const spec=await (await fetch('web.json')).json()
 const {module,query,adapter}=await instantiate({spec,wasm:await bytes('shinki_emu_core.wasm'),
      glue:await bytes('bindings.js'),adapter:await bytes('adapter.js')})
 if (typeof query!=='function'||typeof adapter.open!=='function'||typeof module.openPortableSession!=='function'
      ||typeof module.renderAudio!=='function'||typeof module.acknowledgeAudio!=='function')throw Error('Incomplete Worker')
 postMessage('ok')
} catch(e){postMessage(String(e.stack||e))}
""")
with sync_playwright() as pw:
    browser=pw.chromium.launch(channel='chrome',headless=True,args=['--mute-audio'])
    page=browser.new_page()
    def route(r):
        name=r.request.url.split('/')[-1]
        if r.request.url=='https://localhost/'+name and name in {'index.html','worker.js','bindings.js','adapter.js','web.json','shinki_emu_core.wasm','core-loader.js'}:
            r.fulfill(path=str(out/name))
        else:
            r.abort()
    page.route('**/*',route)
    page.goto('https://localhost/index.html')
    result=page.evaluate("""() => new Promise(resolve=>{
        const w=new Worker('./worker.js',{type:'module'})
        w.onmessage=e=>resolve(e.data)
        w.onerror=e=>resolve(e.message)
        setTimeout(()=>resolve('timeout'),30000)
    })""")
    browser.close()
    assert result=='ok',result
print('Manager Worker query verified',entry['sha256'])
