#include "shinki_emu.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define LOAD(path) GetProcAddress(LoadLibraryA(path), "shinki_emu_query")
#else
#include <dlfcn.h>
#define LOAD(path)                                                             \
  dlsym(dlopen(path, RTLD_NOW | RTLD_LOCAL), "shinki_emu_query")
#endif
#define B(x)                                                                   \
  (ShinkiEmuBytes) { (const uint8_t *)x, strlen(x) }
int main(int argc, char **argv) {
  assert(argc == 2);
  ShinkiEmuQuery query = (ShinkiEmuQuery)LOAD(argv[1]);
  assert(query);
  const ShinkiEmuCoreApi *api = NULL;
  assert(query(3, &api) == 1 && !api);
  assert(!query(4, &api) && api->layout == ShinkiEmuCORE_LAYOUT &&
         api->header.size == sizeof(*api));
  ShinkiEmuDescriptor d = {0};
  assert(!api->describe(&d, NULL) && d.header.version == 4);
  assert(!d.behavior(B("shinki.emu.cpu_surface"), 1));
  assert(!d.behavior(B("shinki.emu.caption_output"), 1));
  assert(d.behavior(B("shinki.emu.caption_output"), 2) == ShinkiEmuINCOMPATIBLE);
  assert(d.behavior(B("shinki.emu.text_hook"), 1) == ShinkiEmuUNSUPPORTED);
  const void *ext = NULL;
  assert(!api->extension(B("shinki.emu.audio_output"), 1, &ext) && ext);
  assert(!api->extension(B("shinki.emu.cpu_frame"), 1, &ext) && ext);
  assert(!api->extension(B("shinki.emu.probe"), 1, &ext) && ext);
  ShinkiEmuProbeResult p;
  assert(((const ShinkiEmuProbeV1 *)ext)->probe(B("."), &p, NULL) == 8);
  printf("%.*s / %.*s v%u %llx CPU frame + negative probe OK\n",
         (int)d.plugin_id.len, d.plugin_id.data, (int)d.family_id.len,
         d.family_id.data, api->header.version,
         (unsigned long long)api->layout);
}
