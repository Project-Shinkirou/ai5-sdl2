// No VM or game fixture. Exercise the adapter's session and immutable lease.
#include "core.cpp"
#include <cassert>
#include <cstdio>
int main() {
  auto *session = new Session;
  session->name = "ai5-lease-" + std::to_string(std::random_device{}());
#ifndef _WIN32
  session->name.insert(0, "/");
#endif
  session->p = connect_map(session->name.c_str(), 1);
  assert(session->p);
  session->epoch = 9;
  session->info = {1, 1, 1, 2, 1, {2, 1}, {2, 1}, 8};
  ShinkiEmuFrameSurface first{}, next{};
  assert(!frame(session, {}, &first, nullptr) && !first.state);
  auto &s = *session->p;
  s.width = 2;
  s.height = 1;
  s.generation = 3;
  s.pixels[0] = 42;
  assert(!frame(session, {}, &first, nullptr) && first.state == 1);
  assert(!frame(session, first.identity, &next, nullptr) && next.state == 2);
  s.pixels[0] = 12;
  ShinkiEmuInputEvent e{};
  e.kind = 1;
  e.logical_key = bytes("Enter");
  e.pressed = 1;
  assert(!input(session,&e,1,nullptr));
  assert(s.head == 1 && !strcmp(s.input[0].key, "Return"));
  cancel(session);
  assert(s.stop == 1);
  assert(!finish(session, nullptr));
  assert(first.cpu.pixels.len == 8 && first.cpu.pixels.data[0] == 42);
  first.cpu.release(first.cpu.owner);
  puts("pending, ready, unchanged, key, cancellation and post-close lease OK");
}
