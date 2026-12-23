// One isolated MEMFS per Worker. Game bytes stay in the host until first read.
const grant = '.shinki/ai5win/'
export function open(module, query, host) {
  const m = module.instance(), fs = m.FS
  if (m.ai5Used || m.activeSession) throw Error('AI5 requires a fresh Worker')
  if (!Array.isArray(host.paths) || host.paths.length !== host.files?.length ||
      !(host.saves instanceof Map) || typeof host.write !== 'function' ||
      typeof host.remove !== 'function' || typeof host.readAt !== 'function')
    throw Error('Missing AI5 file capabilities')
  m.ai5Used = true
  fs.mkdirTree('/game')
  fs.mount(fs.filesystems.MEMFS, {}, '/game')
  let mounted = true
  function release() {
    if (!mounted) return
    mounted = false
    fs.chdir('/')
    fs.unmount('/game')
  }
  const path = name => {
    if (!name || /[\\:\0]/.test(name) || name.split('/').some(s => !s || s === '.' || s === '..'))
      throw Error('Invalid AI5 path')
    const full = '/game/' + name
    fs.mkdirTree(full.slice(0, full.lastIndexOf('/')))
    return full
  }
  const prior = new Map(), lazy = new WeakSet()
  try {
    for (const [key, value] of host.saves) {
      if (!key.startsWith(grant)) continue
      const name = key.slice(grant.length)
      fs.writeFile(path(name), value)
      prior.set(name, value.slice())
    }
    host.paths.forEach((name, i) => {
      if (prior.has(name) || name.startsWith('.shinki/')) return
      const file = host.files[i]
      const node = fs.create(path(name), 0o666)
      const ops = node.stream_ops, attr = node.node_ops
      node.usedBytes = file.size
      lazy.add(node)
      function read(stream, dst, off, count, position) {
        let done = 0
        while (done < count && position + done < file.size) {
          const n = Math.min(file.size - position - done, count - done, 1048576)
          const amount = host.readAt(i, position + done, dst.subarray(off + done, off + done + n))
          if (!(amount > 0 && amount <= n)) throw Error('AI5 read failed')
          done += amount
        }
        return done
      }
      function detach(truncate) {
        if (!lazy.has(node)) return
        const bytes = new Uint8Array(truncate ? 0 : file.size)
        read(null, bytes, 0, bytes.length, 0)
        node.contents = bytes
        node.usedBytes = bytes.length
        lazy.delete(node)
      }
      node.node_ops = {...attr, setattr(n, change) {
        if ('size' in change) detach(change.size === 0)
        return attr.setattr(n, change)
      }}
      node.stream_ops = {...ops,
        read(...args) { return lazy.has(node) ? read(...args) : ops.read(...args) },
        write(...args) { detach(false); return ops.write(...args) },
        mmap(...args) {
          if (!lazy.has(node)) return ops.mmap(...args)
          // Read-only mappings must never turn an archive into a save.
          const [, , , prot] = args
          if (prot & 2) throw Error('Unsupported writable game mapping')
          const bytes = new Uint8Array(file.size)
          read(null, bytes, 0, bytes.length, 0)
          node.contents = bytes
          try { return ops.mmap(...args) } finally { node.contents = null }
        }
      }
    })
    function flush() {
      try {
        const missing = new Set(prior.keys())
        function walk(dir) {
          for (const base of fs.readdir('/game/' + dir)) {
            if (base === '.' || base === '..') continue
            const name = dir + base, full = '/game/' + name
            const node = fs.lookupPath(full).node
            if (fs.isDir(node.mode)) { walk(name + '/'); continue }
            if (!fs.isFile(node.mode) || lazy.has(node)) continue
            missing.delete(name)
            const bytes = fs.readFile(full), old = prior.get(name)
            if (old && old.length === bytes.length && bytes.every((v,j) => v === old[j])) continue
            host.write(grant + name, bytes)
            prior.set(name, bytes.slice())
          }
        }
        walk('')
        for (const name of missing) { host.remove(grant + name); prior.delete(name) }
      } finally { if (!m.activeSession) release() }
    }
    const session = module.openPortableSession(host, {audio:true, userFiles:[grant], periodic:true, flush})
    const step = session.step
    session.step = time => {
      step(time)
      if (m.activeSession && m._ai5_web_finished()) session.requestClose()
    }
    for (const key of ['requestClose', 'free']) {
      const close = session[key]
      session[key] = () => { try { close() } finally { release() } }
    }
    return session
  } catch (error) { release(); throw error }
}
