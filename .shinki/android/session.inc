// Loaded from the core's own installed directory. Never execute game files.
using Run = int (*)(Shared *, size_t, const char *);
struct Runtime {
  void *module = nullptr;
  Run run = nullptr;
  Runtime() {
    Dl_info info{};
    if (!dladdr((void *)&probe, &info) || !info.dli_fname) throw 1;
    auto file = fs::path(info.dli_fname).parent_path() / "libai5_runtime.so";
    if (!file.is_absolute()) throw 1;
    module = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!module) throw 1;
    run = reinterpret_cast<Run>(dlsym(module, "ai5_runtime_v1"));
    if (!run) { dlclose(module); throw 1; }
  }
  ~Runtime() { dlclose(module); }
};
std::thread owner;
std::atomic<unsigned> result{ShinkiEmuSESSION_RUNNING};
void check() { state = result.load(); }
void launch(const fs::path &dir) {
  auto runtime = std::make_unique<Runtime>();
  p = new Shared{};
  owner = std::thread([this, dir, vm=std::move(runtime)]() mutable {
    try {
      for (;;) {
        int status = vm->run(p, sizeof(*p), dir.c_str());
        vm.reset();
        if (status != 75 || LOAD(p->stop)) {
          result.store(!status || LOAD(p->stop) ? ShinkiEmuSESSION_FINISHED : ShinkiEmuSESSION_FAILED);
          return;
        }
        // Shuusaku requests restart. Recreate the isolated VM, never execv.
        vm = std::make_unique<Runtime>();
      }
    } catch (...) { result.store(ShinkiEmuSESSION_FAILED); }
  });
}
