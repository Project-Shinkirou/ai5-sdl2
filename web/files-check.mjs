// Pure file interface check with the Emscripten MEMFS test build. No game.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import init from '../.local/fs-check.mjs'
const {open} = await import('data:text/javascript;base64,' +
  readFileSync(new URL('adapter.js', import.meta.url)).toString('base64'))
const m = await init()
const fs=m.FS
let reads=0, writes=0
const original=new Uint8Array([3,4,5])
const host={
  paths:['probe.bin'], files:[{size:3}], saves:new Map(),
  readAt(i,off,dst) { reads++; dst.set(original.subarray(off,off+dst.length)); return dst.length },
  write(key,bytes) { writes++; host.saves.set(key,bytes.slice()) },
  remove(key) { host.saves.delete(key) }
}
let options
const bridge={instance:()=>m, openPortableSession(h,o) {
   options=o
   m.activeSession=true
   return {free(){o.flush();m.activeSession=false}}
}}
const api=open(bridge,null,host)
assert.equal(reads,0)
assert.deepEqual(fs.readFile('/game/probe.bin'),original)
options.flush()
assert.equal(writes,0)
const stream=fs.open('/game/probe.bin','r+')
fs.write(stream,new Uint8Array([7]),0,1,1)
fs.close(stream)
options.flush()
assert.deepEqual(host.saves.get('.shinki/ai5win/probe.bin'),new Uint8Array([3,7,5]))
assert.deepEqual(original,new Uint8Array([3,4,5]))
options.flush()
assert.equal(writes,1)
fs.unlink('/game/probe.bin')
api.free()
assert.equal(host.saves.size,0)
assert.throws(()=>open(bridge,null,host),/fresh Worker/)
console.log('MEMFS lazy read, isolated overlay, deduplication, deletion and close OK')
