#undef SDL_PollEvent
#undef SDL_RenderPresent
#undef SDL_GetMouseState
#define BRIDGE_IMPL
#include "hooks.h"
#include "bridge.h"
#include <stdlib.h>
#include <string.h>
static struct Shared *s;
static int x, y;
static Uint32 buttons;
static SDL_AudioStream *converter;
void ai5_attach(const char *name) {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  SDL_SetMainReady();
#endif
  s = connect_map(name, 0);
  if (!s)
    exit(2);
#ifdef AI5_ANDROID_DSO
  if (!SDL_SetHintWithPriority(SDL_HINT_AUDIODRIVER, "dummy", SDL_HINT_OVERRIDE) ||
      !SDL_SetHintWithPriority(SDL_HINT_VIDEODRIVER, "dummy", SDL_HINT_OVERRIDE) ||
      !SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE))
    ai5_finish(1);
#else
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  SDL_setenv("SDL_RENDER_DRIVER", "software", 1);
#endif
}
void ai5_present(SDL_Renderer *r) {
  int w, h;
  if (!SDL_GetRendererOutputSize(r, &w, &h) && w > 0 && h > 0 && w <= 1920 &&
      h <= 1080 && CLAIM(s->busy)) {
    if (!SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_RGBA32, s->pixels,
                              w * 4)) {
      s->width = w;
      s->height = h;
      s->generation++;
    }
    STORE(s->busy, 0);
  }
  SDL_RenderPresent(r);
}
Uint32 ai5_mouse(int *a, int *b) {
  if (a)
    *a = x;
  if (b)
    *b = y;
  return buttons;
}
int ai5_poll(SDL_Event *e) {
#ifdef __EMSCRIPTEN__
  ai5_web_checkpoint();
#elif defined(AI5_ANDROID_DSO)
    ai5_checkpoint();
#endif
  if (LOAD(s->stop))
    exit(0);
  unsigned t = LOAD(s->tail);
  if (!e || t == LOAD(s->head))
    return SDL_PollEvent(e);
  struct Event v = s->input[t % 256];
  STORE(s->tail, t + 1);
  SDL_zero(*e);
  SDL_Window *win = SDL_GetMouseFocus();
  Uint32 id = win ? SDL_GetWindowID(win) : 1;
  if (v.kind == 1) {
    e->type = v.down ? SDL_KEYDOWN : SDL_KEYUP;
    e->key.windowID = id;
    e->key.state = v.down;
    e->key.keysym.sym = SDL_GetKeyFromName(v.key);
    e->key.keysym.scancode = SDL_GetScancodeFromKey(e->key.keysym.sym);
  } else if (v.kind == 2) {
    e->type = SDL_MOUSEMOTION;
    e->motion.windowID = id;
    e->motion.x = x = v.x;
    e->motion.y = y = v.y;
    e->motion.state = buttons;
  } else {
    e->type = v.down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e->button.windowID = id;
    e->button.state = v.down;
    e->button.x = x = v.x;
    e->button.y = y = v.y;
    e->button.button = v.button == 2 ? 3 : v.button == 3 ? 2 : 1;
    if (v.down)
      buttons |= SDL_BUTTON(e->button.button);
    else
      buttons &= ~SDL_BUTTON(e->button.button);
  }
  return 1;
}
void ai5_pcm(Uint8 *data, int len) {
  if (!converter)
    converter =
        SDL_NewAudioStream(AUDIO_F32SYS, 2, 44100, AUDIO_F32SYS, 2, 48000);
  if (!converter || SDL_AudioStreamPut(converter, data, len))
    return;
  float out[2048];
  int n;
  while ((n = SDL_AudioStreamGet(converter, out, sizeof(out))) > 0) {
    unsigned w = LOAD(s->write_pcm);
    if (w - LOAD(s->read_pcm) + n / 4 > 65536)
      continue;
    for (int i = 0; i < n / 4; i++)
      s->pcm[w++ % 65536] = out[i];
    STORE(s->write_pcm, w);
  }
}
void ai5_caption(const char *text) {
  if (CLAIM(s->caption_lock)) {
    SDL_strlcpy(s->text, text, sizeof(s->text));
    s->caption++;
    STORE(s->caption_lock, 0);
  }
}
