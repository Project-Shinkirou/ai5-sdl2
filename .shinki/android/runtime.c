// One isolated player image per session. No process-wide exit or chdir.
#include "../bridge.h"
#include <limits.h>
#include <setjmp.h>
#include <stdlib.h>
#include <stdio.h>
#include <SDL.h>
#include <SDL_ttf.h>
struct Shared *ai5_mobile_shared;
static unsigned claimed;
static const char *root;
static jmp_buf finish;
static int status;
static void (*cleanup[32])(void);
static unsigned count;
static char paths[4][PATH_MAX];
static unsigned slot;
extern int ai5_worker_main(int, char **);

_Noreturn void ai5_finish(int code) {
    status = code;
    longjmp(finish, 1);
}
int ai5_cleanup(void (*callback)(void)) {
    if (count >= sizeof(cleanup)/sizeof(*cleanup)) return -1;
    cleanup[count++] = callback;
    return 0;
}
static SDL_AudioSpec spec;
static Uint64 origin, frames;
static float pcm[8192];
void ai5_mobile_audio(SDL_AudioSpec *want) {
    if (!want->callback || want->freq!=44100 || want->channels!=2 ||
        want->format!=AUDIO_F32 || !want->samples || want->samples>4096) ai5_finish(1);
    spec=*want;
    origin=SDL_GetTicks64();
}
void ai5_checkpoint(void) {
    if (spec.callback) {
        Uint64 due=(SDL_GetTicks64()-origin)*441/10;
        for(int i=0;i<4 && frames<due;i++) {
            if (LOAD(ai5_mobile_shared->write_pcm)-LOAD(ai5_mobile_shared->read_pcm)>45000) break;
            spec.callback(spec.userdata,(Uint8*)pcm,spec.samples*8);
            frames+=spec.samples;
        }
    }
    if (LOAD(ai5_mobile_shared->stop)) ai5_finish(0);
}
const char *ai5_path(const char *path) {
    if (!path || !*path || !root) return "";
    size_t n = strlen(root);
    if (path[0]=='/') {
        if (strncmp(path,root,n) || (path[n] && path[n]!='/')) return "";
        path += n;
        if (*path=='/') path++;
    }
    for (const char *p=path; *p;) {
        const char *end = strchr(p,'/');
        if (!end) end = p + strlen(p);
        if (end-p==2 && !memcmp(p,"..",2)) return "";
        p = end + (*end != 0);
    }
    char *out = paths[slot++ % 4];
    int size=snprintf(out,PATH_MAX,"%s/%s",root,path);
    return size>0 && size<PATH_MAX ? out : "";
}
__attribute__((visibility("default")))
int ai5_runtime_v1(struct Shared *shared, size_t size, const char *directory) {
    if (!shared || size!=sizeof(*shared) || !directory || *directory!='/' ||
        !CLAIM(claimed)) return 1;
    ai5_mobile_shared=shared;
    root=directory;
    if (!setjmp(finish)) {
        char name[]="ai5", token[]="in-process";
        char *args[]={name,token,NULL};
        status=ai5_worker_main(2,args);
    }
    while (count) cleanup[--count]();
    if (TTF_WasInit()) TTF_Quit();
    SDL_Quit();
    root=NULL;
    ai5_mobile_shared=NULL;
    return status;
}
