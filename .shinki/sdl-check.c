#include "bridge.h"
#include "hooks.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  char name[80];
  snprintf(name, sizeof name, "/ai5-test-%d", getpid());
  struct Shared *p = connect_map(name, 1);
  assert(p);
  ai5_attach(name);
  assert(!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO));
  assert(!strcmp(SDL_GetCurrentAudioDriver(), "dummy"));
  SDL_Window *win = SDL_CreateWindow("test", 0, 0, 32, 32, 0);
  assert(win);
  SDL_Renderer *r = SDL_CreateRenderer(win, -1, 0);
  assert(r);
  SDL_SetRenderDrawColor(r, 13, 17, 23, 255);
  SDL_RenderClear(r);
  ai5_present(r);
  assert(p->generation == 1 && p->pixels[0] == 13 && p->pixels[1] == 17 &&
         p->pixels[2] == 23);
  p->input[0] = (struct Event){2, 0, 0, 11, 12, ""};
  STORE(p->head, 1);
  SDL_Event e;
  assert(ai5_poll(&e) && e.type == SDL_MOUSEMOTION && e.motion.x == 11 &&
         e.motion.y == 12);
  float pcm[4096] = {0};
  for (int i = 0; i < 4096; i++)
    pcm[i] = 0.15f;
  ai5_pcm((Uint8 *)pcm, sizeof(pcm));
  assert(p->write_pcm > 0 && p->pcm[200] > 0);
  ai5_caption("test");
  assert(p->caption == 1 && !strcmp(p->text, "test"));
  printf("driver=%s, pcm=%u floats, RGBA + input + caption OK\n",
         SDL_GetCurrentAudioDriver(), p->write_pcm);
  SDL_DestroyRenderer(r);
  SDL_DestroyWindow(win);
  SDL_Quit();
}
