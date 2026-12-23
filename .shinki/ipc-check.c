// Verify the native shared-memory wire layout across toolchains.
#include "bridge.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
int main(int argc, char **argv) {
#ifdef _MSC_VER
    char key[80], command[160];
    snprintf(key, sizeof key, "ai5-check-%lu", GetCurrentProcessId());
    struct Shared *s = connect_map(key, 1);
    assert(s);
    s->input[255].x = 4321;
    STORE(s->head, 256);
    snprintf(command, sizeof command, "ipc-peer.exe %s", key);
    STARTUPINFOA si = {0};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {0};
    assert(CreateProcessA(".local\\ipc-peer.exe", command, NULL, NULL, FALSE,
                          CREATE_NO_WINDOW, NULL, NULL, &si, &pi));
    assert(WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0);
    DWORD code;
    assert(GetExitCodeProcess(pi.hProcess, &code) && !code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    assert(LOAD(s->generation) == 9 && s->pixels[sizeof(s->pixels)-1] == 123);
    assert(s->pcm[65535] == .5f && !strcmp(s->text,"caption"));
    CloseHandle(s->creator);
    printf("MSVC/MinGW IPC event, PCM, caption, frame passed (%zu bytes)\n", sizeof *s);
#else
    assert(argc == 2);
    struct Shared *s = connect_map(argv[1], 0);
    assert(s && LOAD(s->head) == 256 && s->input[255].x == 4321);
    s->pcm[65535] = .5f;
    memcpy(s->text,"caption",8);
    s->pixels[sizeof(s->pixels)-1] = 123;
    STORE(s->generation, 9);
#endif
    UnmapViewOfFile(s);
    return 0;
}
