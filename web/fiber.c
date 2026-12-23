// One VM per Worker. The original recursive VM stack survives each tick.
#include <emscripten/fiber.h>
#include <emscripten.h>
#include <SDL.h>
#include "../.shinki/bridge.h"
struct Shared *ai5_web_shared;
unsigned ai5_web_status;
static emscripten_fiber_t host, engine;
static _Alignas(16) unsigned char stack[4194304], unwind[1048576], resume[1048576];
static uint64_t now, wake, audio_base, mixed;
static int budget, in_vm;
EMSCRIPTEN_KEEPALIVE int ai5_web_finished(void) { return ai5_web_status==5; }
static SDL_AudioSpec audio;
static float buffer[8192];
extern int ai5_worker_main(int, char **);
_Noreturn void ai5_worker_exit(int status) {
    ai5_web_status = status ? 4 : 5;
    emscripten_fiber_swap(&engine,&host);
    __builtin_trap();
}
static void run(void *ignored) {
    char name[]="ai5", key[]="local";
    char *argv[]={name,key,NULL};
    if (chdir("/game")) ai5_worker_exit(1);
    ai5_worker_exit(ai5_worker_main(2,argv));
}
void ai5_web_begin(struct Shared *p) {
    ai5_web_shared=p;
    ai5_web_status=1;
    emscripten_fiber_init_from_current_context(&host,resume,sizeof resume);
    emscripten_fiber_init(&engine,run,NULL,stack,sizeof stack,unwind,sizeof unwind);
}
void ai5_web_checkpoint(void) {
    if (in_vm && --budget <= 0) emscripten_fiber_swap(&engine,&host);
}
Uint32 ai5_web_ticks(void) { ai5_web_checkpoint(); return now/1000000; }
void ai5_web_delay(Uint32 ms) {
    wake=now+(uint64_t)ms*1000000;
    emscripten_fiber_swap(&engine,&host);
}
void ai5_web_audio(SDL_AudioSpec *spec) {
    if (spec->format!=AUDIO_F32SYS || spec->channels!=2 || spec->freq!=44100 ||
        !spec->samples || spec->samples>4096) ai5_worker_exit(1);
    audio=*spec;
    audio_base=now;
}
void ai5_web_step(uint64_t ns) {
    if (ai5_web_status!=1) return;
    if (ns>now) now=ns;
    if (audio.callback) {
        uint64_t target=(now-audio_base)/1000000*441/10;
        if (target>mixed+44100) audio_base=now, mixed=target=0;
        for(int i=0;i<6 && mixed<target;i++){
            if (ai5_web_shared->write_pcm-ai5_web_shared->read_pcm>45000) break;
            audio.callback(audio.userdata,(Uint8*)buffer,audio.samples*8);
            mixed+=audio.samples;
        }
    }
    budget=2048;
    if (now>=wake) {
        in_vm=1;
        emscripten_fiber_swap(&host,&engine);
        in_vm=0;
    }
}
void ai5_web_end(void) {
    ai5_web_shared=NULL;
    audio.callback=NULL;
    chdir("/");
}
