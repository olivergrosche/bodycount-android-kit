// Repeats what the game does: create a suspended thread, resume it, suspend it at once with SuspendIf, resume it.
// Every thread must still run. Without patches/sdk/03 most of them sleep forever.
#include <rex/platform/thread.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>
#include <unistd.h>
#include <vector>
int main() {
  using namespace rex::platform;
  constexpr int N = 16; static std::atomic<int> ran{0}; std::vector<std::unique_ptr<Thread>> t; int taken = 0;
  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < N; i++) {
    Thread::CreationParameters p; p.stack_size = 1 << 20; p.create_suspended = true;
    t.push_back(Thread::Create(p, [] { ran++; }));
    t.back()->Resume();
    if (t.back()->SuspendIf([](auto, void*) { return false; }, nullptr)) { taken++; t.back()->Resume(); }
  }
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
  std::this_thread::sleep_for(std::chrono::seconds(1));
  printf("ran %d of %d, suspended %d, creation %lld ms -> %s\n", ran.load(), N, taken, (long long)ms, ran == N ? "OK" : "FAILED");
  fflush(stdout); _exit(ran == N ? 0 : 1);
}
