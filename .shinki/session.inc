static int input(S handle, const ShinkiEmuInputEvent *events, size_t n,
                 E *) try {
  if (!handle || (!events && n))
    return 2;
  auto &p = *((Session *)handle)->p;
  unsigned h = LOAD(p.head);
  if (n > 256 - (h - LOAD(p.tail)))
    return 4;
  for (size_t i = 0; i < n; i++) {
    const auto &e = events[i];
    if (e.kind < 1 || e.kind > 3)
      continue;
    auto &v = p.input[h++ % 256];
    v = {e.kind, e.pressed, e.button, (int)e.x, (int)e.y, {}};
    auto key = str(e.logical_key);
    if (key.empty())
      key = str(e.physical_key);
    if (key.find("Key") == 0)
      key.erase(0, 3);
    if (key.find("Arrow") == 0)
      key.erase(0, 5);
    if (key == "Enter")
      key = "Return";
    if (key == "Control" || key == "ControlLeft")
      key = "Left Ctrl";
    if (key == " " || key == "Space")
      key = "Space";
    std::memcpy(v.key, key.data(), std::min(key.size(), sizeof(v.key) - 1));
  }
  STORE(p.head, h);
  return 0;
} catch (...) {
  return 6;
}
static int state(S handle, ShinkiEmuSessionState *result, E *) {
  if (!handle || !result)
    return 2;
  auto &a = *(Session *)handle;
  auto &p = *a.p;
  a.check();
  unsigned r = LOAD(p.read_pcm), w = LOAD(p.write_pcm);
  while (r != w) {
    unsigned n = std::min(w - r, 65536u - r % 65536);
    if (a.audio.write &&
        a.audio.write(a.audio.context, p.pcm + r % 65536, n / 2))
      break;
    r += n;
    STORE(p.read_pcm, r);
  }
  if (a.state != 1 && a.audio.flush)
    a.audio.flush(a.audio.context);
  if (CLAIM(p.caption_lock)) {
    char text[sizeof(p.text)];
    auto id = p.caption;
    if (a.caption != id)
      memcpy(text, p.text, sizeof(text));
    STORE(p.caption_lock, 0);
    if (a.caption != id && a.captions.publish) {
      a.caption = id;
      a.captions.publish(a.captions.context, a.epoch, 1, id, bytes(text), {});
    }
  }
  *result = {a.state, 0, 1, 1, {}};
  return 0;
}
static int frame(S handle, ShinkiEmuFrameIdentity old,
                 ShinkiEmuFrameSurface *out, E *) {
  if (!handle || !out)
    return 2;
  auto &a = *(Session *)handle;
  auto &p = *a.p;
  *out = {};
  if (!CLAIM(p.busy))
    return 0;
  auto g = p.generation;
  if (g) {
    out->identity = {a.epoch, 1, g};
    out->info = a.info;
    if (old.session_epoch == a.epoch && old.output_epoch == 1 &&
        old.generation == g)
      out->state = 2;
    else {
      size_t n = a.info.stride * a.info.raster.height;
      auto W = a.info.raster.width, H = a.info.raster.height;
      if (p.width == W && p.height == H) {
        out->cpu = shinki::copy_rows(p.pixels, sizeof p.pixels, a.info.stride, H);
      } else {
        auto b = (uint8_t *)malloc(n);
        if (b) {
          for (unsigned y = 0; y < H; y++)
            for (unsigned x = 0; x < W; x++)
              memcpy(b + 4 * (y * W + x),
                     p.pixels + 4 * ((y * p.height / H) * p.width + x * p.width / W), 4);
          out->cpu = {{b, n}, b, free};
        }
      }
      if (!out->cpu.owner) {
        STORE(p.busy, 0);
        return 4;
      }
      out->state = 1;
      out->timestamp_ns =
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now().time_since_epoch())
              .count();
    }
  }
  STORE(p.busy, 0);
  return 0;
}
static void cancel(S s) {
  if (!s)
    return;
  auto &a = *(Session *)s;
  STORE(a.p->stop, 1);
  if (a.audio.cancel)
    a.audio.cancel(a.audio.context);
}
static int finish(S s, E *) {
  delete (Session *)s;
  return 0;
}
#ifdef __EMSCRIPTEN__
static int advance(S handle, uint64_t ns, ShinkiEmuFrameIdentity *id, E *err) {
  if (!handle || !id) return 2;
  auto &a = *static_cast<Session *>(handle);
  if (LOAD(a.p->stop)) return 5;
  ai5_web_step(ns);
  ShinkiEmuSessionState snapshot{};
  int rc = state(handle, &snapshot, err);
  *id = {a.epoch, 1, a.p->generation};
  return rc ? rc : a.state == 4 ? 6 : 0;
}
#endif
static int extension(B name, uint32_t version, const void **out) {
  if (!out)
    return 2;
  *out = nullptr;
#ifdef __EMSCRIPTEN__
  static const ShinkiEmuCooperativePumpV1 pump = {{sizeof(pump), 1}, advance};
  if (version == 1 && eq(name, "shinki.emu.cooperative_pump")) *out = &pump;
#endif
  static const ShinkiEmuHeader audio = {sizeof(ShinkiEmuHeader), 1};
  if (version == 1 && eq(name, "shinki.emu.audio_output"))
    *out = &audio;
  static const ShinkiEmuCpuFrameV1 cpu = {{sizeof(cpu), 1}, frame};
  static const ShinkiEmuProbeV1 discovery = {{sizeof(discovery), 1}, probe};
  if (version == 1 && eq(name, "shinki.emu.cpu_frame"))
    *out = &cpu;
  if (version == 1 && eq(name, "shinki.emu.probe"))
    *out = &discovery;
  return *out ? 0 : 1;
}
EXPORT int shinki_emu_query(uint32_t version, const ShinkiEmuCoreApi **out) {
  if (!out)
    return 2;
  static const ShinkiEmuCoreApi api = {{sizeof(api), 4},
                                       ShinkiEmuCORE_LAYOUT,
                                       describe,
                                       start,
                                       input,
                                       state,
                                       cancel,
                                       finish,
                                       extension};
  *out = version == 4 ? &api : nullptr;
  return *out ? 0 : 1;
}
