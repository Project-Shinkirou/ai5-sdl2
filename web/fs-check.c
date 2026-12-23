// Link with the real Emscripten MEMFS. No VM or gameplay fixture.
#include <emscripten.h>
EMSCRIPTEN_KEEPALIVE int fs_check(void) { return sizeof(void *); }
