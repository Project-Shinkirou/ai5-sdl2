#pragma once
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#endif
struct Event {
  unsigned kind, down, button;
  int x, y;
  char key[48];
};
struct Shared {
#ifdef _WIN32
  HANDLE creator;
#endif
  unsigned busy, generation, width, height, stop;
  unsigned head, tail, read_pcm, write_pcm, caption, caption_lock;
  struct Event input[256];
  float pcm[65536];
  char text[8192];
  unsigned char pixels[1920 * 1080 * 4];
};
#if defined(_MSC_VER)
#define LOAD(x) ((unsigned)InterlockedCompareExchange((volatile LONG *)&(x), 0, 0))
#define STORE(x, v) ((void)InterlockedExchange((volatile LONG *)&(x), (LONG)(v)))
#define CLAIM(x) (InterlockedExchange((volatile LONG *)&(x), 1) == 0)
#else
#define LOAD(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define STORE(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define CLAIM(x) (!__atomic_exchange_n(&(x), 1, __ATOMIC_ACQUIRE))
#endif
static inline struct Shared *connect_map(const char *path, int create) {
#ifdef __EMSCRIPTEN__
  extern struct Shared *ai5_web_shared;
  return ai5_web_shared;
#elif defined(__ANDROID__)
  extern struct Shared *ai5_mobile_shared;
  return create ? NULL : ai5_mobile_shared;
#elif defined(_WIN32)
  HANDLE h =
      create ? CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
                                  sizeof(struct Shared), path)
             : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, path);
  if (!h)
    return NULL;
  struct Shared *s =
      (struct Shared *)MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0);
  if (create && s) s->creator = h;
  else CloseHandle(h);
  return s;
#else
  int fd = shm_open(path, create ? O_CREAT | O_EXCL | O_RDWR : O_RDWR, 0600);
  if (fd < 0)
    return NULL;
  if (create && ftruncate(fd, sizeof(struct Shared))) {
    close(fd);
    shm_unlink(path);
    return NULL;
  }
  void *p = mmap(NULL, sizeof(struct Shared), PROT_READ | PROT_WRITE,
                 MAP_SHARED, fd, 0);
  close(fd);
  if (!create || p == MAP_FAILED)
    shm_unlink(path);
  return p == MAP_FAILED ? NULL : (struct Shared *)p;
#endif
}
