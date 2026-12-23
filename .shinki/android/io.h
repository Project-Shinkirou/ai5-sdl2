#pragma once
// Force-include in the original C sources only, never libc or the host.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
const char *ai5_path(const char *);
_Noreturn void ai5_finish(int code);
int ai5_cleanup(void (*callback)(void));
void ai5_checkpoint(void);
struct Shared;
extern struct Shared *ai5_mobile_shared;
#define exit ai5_finish
#define atexit ai5_cleanup
#define fopen(p,m) fopen(ai5_path(p),m)
#define access(p,m) access(ai5_path(p),m)
#define stat(p,s) stat(ai5_path(p),s)
#define realpath(p,s) realpath(ai5_path(p),s)
#define opendir(p) opendir(ai5_path(p))
#define chdir(p) (-1)
