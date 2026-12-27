#include "bridge.h"
#include "shinki_emu.h"
#include "shinki_cpu_bytes.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <thread>
#ifndef _WIN32
#include <dlfcn.h>
#if defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <signal.h>
#include <sys/wait.h>
#define EXPORT extern "C" __attribute__((visibility("default")))
#else
#define EXPORT extern "C" __declspec(dllexport)
#endif

#ifdef __ANDROID__
#include <atomic>
#endif
#ifdef __EMSCRIPTEN__
#include "../web/fiber.hpp"
#endif

namespace fs = std::filesystem;
using B = ShinkiEmuBytes;
using E = ShinkiEmuError;
using S = ShinkiEmuSession;
static_assert(ShinkiEmuCORE_LAYOUT == 0x53484b4900040002ULL);
static B bytes(const char *s) { return {(const uint8_t *)s, strlen(s)}; }
static std::string str(B b) {
  return b.data ? std::string((const char *)b.data, b.len) : "";
}
static bool eq(B b, const char *s) {
  return b.data && b.len == strlen(s) && !memcmp(b.data, s, b.len);
}
static const B format = bytes("ai5win.ini");
static int describe(ShinkiEmuDescriptor *d, E *) {
  if (!d)
    return 2;
  *d = {};
  d->header = {sizeof(*d), 4};
  d->family_id = bytes("ai5win");
  d->plugin_id = bytes("ai5-sdl2");
  d->version = bytes("0.1.0");
  d->display_name = bytes("AI5-SDL2");
  d->family_name = bytes("AI5WIN");
  d->formats = &format;
  d->format_count = 1;
  d->behavior = [](B b, uint32_t v) {
    if (eq(b, "shinki.emu.caption_output") && v)
      return v == 1 ? int(ShinkiEmuOK) : int(ShinkiEmuINCOMPATIBLE);
    return int(shinki_cpu_behavior(b, v));
  };
  return 0;
}
static std::string lower(std::string a) {
  for (auto &c : a)
    if (c >= 'A' && c <= 'Z')
      c += 32;
  return a;
}
static std::string trim(std::string a) {
  a.erase(0, a.find_first_not_of(" \t\r"));
  a.erase(a.find_last_not_of(" \t\r") + 1);
  return a;
}
static const char *detect(const fs::path &root) {
  static const struct {
    const char *title, *id;
  } profiles[] = {
#include "profiles.inc"
  };
  fs::path ini[4];
  bool mes = false;
  const char *names[] = {"ai5eng.ini", "ai5win.ini", "syuusaku.ini",
                         "aiwin.ini"};
  for (auto &entry : fs::directory_iterator(root)) {
    if (entry.is_symlink() || !entry.is_regular_file())
      continue;
    auto n = lower(entry.path().filename().u8string());
    for (int i = 0; i < 4; i++)
      if (n == names[i])
        ini[i] = entry.path();
    if (n == "mes.arc" || n == "start.mes" || n == "data.arc")
      mes = true;
  }
  if (!mes)
    return nullptr;
  for (int i = 0; i < 4; i++) {
    if (ini[i].empty())
      continue;
    if (fs::file_size(ini[i]) > 1048576)
      return nullptr;
    std::ifstream file(ini[i], std::ios::binary);
    bool config = false;
    for (std::string line; std::getline(file, line);) {
      line = trim(line);
      if (line.empty())
        continue;
      if (line.front() == '[')
        config = lower(line) == "[config]";
      auto k = line.find('=');
      if (config && k != line.npos &&
          lower(trim(line.substr(0, k))) == "title") {
        for (auto p : profiles)
          if (trim(line.substr(k + 1)) == p.title)
            return p.id;
        return nullptr;
      }
    }
    return i == 2 && config ? "shuusaku" : nullptr;
  }
  return nullptr;
}
static int probe(B path, ShinkiEmuProbeResult *r, E *) try {
  if (!r || !path.data || !path.len || memchr(path.data, 0, path.len))
    return 2;
  auto id = detect(fs::u8path(str(path)));
  if (!id)
    return 8;
  *r = {bytes(id), format, 9500, 0};
  return 0;
} catch (...) {
  return 8;
}

struct Session {
  Shared *p = nullptr;
  uint64_t epoch = 0;
  unsigned caption = 0, state = 1;
  ShinkiEmuSurfaceInfo info{};
  ShinkiEmuAudioOutputV1 audio{};
  ShinkiEmuCaptionV1 captions{};
  std::string name;
#ifdef __EMSCRIPTEN__
  void check() { state = ai5_web_status; }
  void launch(const fs::path &) { ai5_web_begin(p); }
#elif defined(__ANDROID__)
#include "android/session.inc"
#elif defined(_WIN32)
  HANDLE child = nullptr;
  void check() {
    DWORD status;
    if (child && GetExitCodeProcess(child, &status) && status != STILL_ACTIVE) {
      state = status ? 4 : 5;
      CloseHandle(child);
      child = nullptr;
    }
  }
  void launch(const fs::path &dir) {
    HMODULE mod;
    wchar_t path[32768];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCWSTR)&probe, &mod) ||
        !GetModuleFileNameW(mod, path, 32768))
      throw 1;
    auto root = fs::path(path).parent_path();
    auto exe = root / L"Resources" / L"worker" / L"ai5.exe";
    if (!fs::is_regular_file(exe))
      exe = root / L"ai5.exe";
    if (!fs::is_regular_file(exe))
      throw 1;
    auto args =
        L"\"" + exe.wstring() + L"\" " + std::wstring(name.begin(), name.end());
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, dir.c_str(), &si, &pi))
      throw 1;
    CloseHandle(pi.hThread);
    child = pi.hProcess;
  }
#else
  pid_t child = 0;
  void check() {
    int status;
    if (child > 0 && waitpid(child, &status, WNOHANG) == child) {
      state = WIFEXITED(status) && !WEXITSTATUS(status) ? 5 : 4;
      child = 0;
    }
  }
  void launch(const fs::path &dir) {
    Dl_info info{};
    if (!dladdr((void *)&probe, &info))
      throw 1;
    auto root = fs::absolute(info.dli_fname).parent_path();
    auto exe = root / "Resources" / "ai5";
    if (!fs::is_regular_file(exe))
      exe = root / "ai5";
#if defined(__linux__) && !defined(__ANDROID__)
    // Older Manager builds unpack verified resources without the ZIP mode.
    // Only restore owner execute on our installed, single-link private worker.
    if (exe == root / "Resources" / "ai5" && access(exe.c_str(), X_OK)) {
      int dirfd = open((root / "Resources").c_str(), O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
      if (dirfd < 0)
        throw 1;
      int fd = openat(dirfd, "ai5", O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
      close(dirfd);
      if (fd < 0)
        throw 1;
      struct stat st{};
      bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_uid == geteuid() &&
                st.st_nlink == 1 && !(st.st_mode & (S_ISUID | S_ISGID | S_IWGRP | S_IWOTH)) &&
                !fchmod(fd, S_IRUSR | S_IWUSR | S_IXUSR);
      close(fd);
      if (!ok)
        throw 1;
    }
#endif
    if (access(exe.c_str(), X_OK))
      throw 1;
    child = fork();
    if (child < 0)
      throw 1;
    if (!child) {
      if (!chdir(dir.c_str()))
        execl(exe.c_str(), "ai5", name.c_str(), (char *)nullptr);
      _exit(127);
    }
  }
#endif
  ~Session() {
    if (!p)
      return;
    STORE(p->stop, 1);
#ifdef __EMSCRIPTEN__
    ai5_web_end();
    delete p;
#elif defined(__ANDROID__)
    if (owner.joinable()) owner.join();
    delete p;
#else
    for (int i = 0; i < 50 && child; i++) {
      check();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
#ifdef _WIN32
    if (child) {
      TerminateProcess(child, 1);
      WaitForSingleObject(child, INFINITE);
      CloseHandle(child);
    }
    CloseHandle(p->creator);
    UnmapViewOfFile(p);
#else
    if (child > 0) {
      kill(child, SIGKILL);
      waitpid(child, nullptr, 0);
    }
    munmap(p, sizeof(Shared));
    shm_unlink(name.c_str());
#endif
#endif
  }
};
static int start(const ShinkiEmuOpenRequest *r, ShinkiEmuOpenResult *out,
                 E *err) try {
  if (!r || !out || r->header.version != 4 || r->header.size < sizeof(*r) ||
      r->render_extent.width || r->render_extent.height ||
      (r->service_count && !r->services))
    return 2;
  ShinkiEmuProbeResult found{};
  if (int st = probe(r->game_path, &found, err))
    return st;
  auto a = std::make_unique<Session>();
  fs::path data;
  for (size_t i = 0; i < r->service_count; i++) {
    auto &v = r->services[i];
    if (!v.table || v.version != 1)
      continue;
    if (eq(v.name, "shinki.emu.directories") &&
        v.size >= sizeof(ShinkiEmuHostDirectoriesV1))
      data = fs::u8path(
          str(((const ShinkiEmuHostDirectoriesV1 *)v.table)->data_directory));
    if (eq(v.name, "shinki.emu.audio_output") && v.size >= sizeof(a->audio))
      memcpy(&a->audio, v.table, sizeof(a->audio));
    if (eq(v.name, "shinki.emu.caption") && v.size >= sizeof(a->captions))
      memcpy(&a->captions, v.table, sizeof(a->captions));
  }
#ifdef __EMSCRIPTEN__
  if (!a->audio.write || !a->audio.flush || ai5_web_shared) return 3;
  fs::path target("/game");
  a->p = new Shared{};
#else
  if (data.empty()) {
#ifdef _WIN32
    if (const char *dir = getenv("LOCALAPPDATA"))
      data = fs::path(dir) / "ShinkiEMU";
#else
    if (const char *dir = getenv("XDG_DATA_HOME"))
      data = fs::path(dir) / "ShinkiEMU";
    else if (const char *dir = getenv("HOME"))
      data = fs::path(dir) / ".local/share/ShinkiEMU";
#endif
  }
  if (!data.is_absolute())
    return 1;
  if (a->audio.write &&
      (a->audio.header.version != 1 || a->audio.header.size < sizeof(a->audio)))
    return 2;
  auto root = fs::canonical(fs::u8path(str(r->game_path)));
  uint64_t key = 14695981039346656037ULL;
  for (unsigned char c : root.u8string())
    key = (key ^ c) * 1099511628211ULL;
  auto target = fs::weakly_canonical(data / "ai5-sdl2" / str(found.game_id) /
                                     std::to_string(key));
  auto relative = target.lexically_relative(root);
  if (!relative.empty() && *relative.begin() != "..")
    return 2;
  if (!fs::exists(target)) {
    auto stage = target;
    stage += ".partial-" + std::to_string(std::random_device{}());
    fs::create_directories(target.parent_path());
    if (!fs::create_directory(stage))
      return 3;
    for (auto &entry : fs::recursive_directory_iterator(root)) {
      if (entry.is_symlink())
        continue;
      auto dst = stage / entry.path().lexically_relative(root);
      if (entry.is_directory())
        fs::create_directory(dst);
      else if (entry.is_regular_file()) {
        fs::copy_file(entry.path(), dst);
        fs::permissions(dst, fs::perms::owner_write, fs::perm_options::add);
      }
    }
    fs::rename(stage, target);
  }
#ifndef __ANDROID__
  a->name = "/ai5-" + std::to_string(std::random_device{}()) + "-" +
            std::to_string(std::random_device{}());
#ifdef _WIN32
  a->name.erase(0, 1);
#endif
  a->p = connect_map(a->name.c_str(), 1);
  if (!a->p)
    return 6;
#endif
#endif
  a->epoch = r->session_epoch;
  unsigned h = eq(found.game_id, "doukyuusei2") ||
                       eq(found.game_id, "kakyuusei") ||
                       str(found.game_id).find("yuno") == 0
                   ? 400
                   : 480;
  a->info = {1, 1, 1, 2, 1, {640, h}, {640, h}, 2560};
  a->launch(target);
  *out = {a.get(), 1, 1, a->info};
  a.release();
  return 0;
} catch (...) {
  return 6;
}

#include "session.inc"
