#pragma once
#include <SDL.h>
void ai5_attach(const char *);
void ai5_present(SDL_Renderer *);
int ai5_poll(SDL_Event *);
Uint32 ai5_mouse(int *, int *);
void ai5_pcm(Uint8 *, int);
void ai5_caption(const char *);
#ifndef BRIDGE_IMPL
#define SDL_RenderPresent ai5_present
#define SDL_PollEvent ai5_poll
#define SDL_GetMouseState ai5_mouse
#endif
