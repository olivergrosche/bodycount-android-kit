// From BodycountRecomp (c) 2026 Nikolai Gorb, MIT license (LICENSES/BodycountRecomp.txt), adapted to ReXGlue 0.16.
#include "generated/default/bodycount_funcs.h"

#include <jni.h>
#include <time.h>

#include <algorithm>
#include <atomic>

#include "frame_rate.h"
#include "guest_memory.h"

REX_EXTERN(__imp__sub_82771000);
REX_EXTERN(__imp__sub_822E2048);
REX_EXTERN(__imp__sub_822DAD40);

namespace
{
  using bodycount::timing::kConsoleFps;
  namespace guest = bodycount::guest;

  // The engine's frame timer.
  constexpr uint32_t kTimerMode = 8;     // u32
  constexpr uint32_t kTimerCap = 24;     // double, the longest step
  constexpr uint32_t kTimerCapped = 57;  // u8

  // The game's dt, set once a frame by sub_82C28D48.
  constexpr uint32_t kGameDt = 0x83145F38;

  // The D3D device's presentation interval: how many 60 Hz vblanks a frame stays on the screen.
  constexpr uint32_t kDeviceInterval = 13872;

  enum TimerMode : uint32_t
  {
    kMeasured = 1,
    kFixedStep = 3,
  };

  // 30 (console) or 60, switched from the touch overlay.
  std::atomic<int32_t> g_target_fps{60};
  std::atomic<float> g_dt{1.0f / kConsoleFps};
} // namespace

namespace bodycount::timing
{
  float GameDt() { return g_dt.load(std::memory_order_relaxed); }

  float ConsoleSteps() { return GameDt() * float(kConsoleFps); }
} // namespace bodycount::timing

extern "C" JNIEXPORT void JNICALL Java_io_super7_touchpad_TouchPadActivity_setFps(JNIEnv *, jclass, jint fps)
{
  g_target_fps.store(fps > kConsoleFps ? 60 : kConsoleFps, std::memory_order_relaxed);
}

REX_EXTERN(__imp__sub_82C28D48);

// Sets the game's dt.
REX_HOOK_RAW(sub_82C28D48)
{
  __imp__sub_82C28D48(ctx, base);
  g_dt.store(guest::LoadF32(base, kGameDt), std::memory_order_relaxed);
}

// The timer's update, once a frame from the main loop (r3 = timer).
REX_HOOK_RAW(sub_82771000)
{
  const uint32_t timer = ctx.r3.u32;
  const uint32_t mode = guest::LoadU32(base, timer + kTimerMode);
  if (g_target_fps.load(std::memory_order_relaxed) > kConsoleFps && mode == kFixedStep)
  {
    // The step never gets longer than the console's: a slow frame slows the game down, as it
    // always did, instead of giving the physics a step they never had to take.
    const double cap = guest::LoadF64(base, timer + kTimerCap);
    const uint8_t capped = base[timer + kTimerCapped];
    guest::StoreU32(base, timer + kTimerMode, kMeasured);
    guest::StoreF64(base, timer + kTimerCap, 1.0 / kConsoleFps);
    base[timer + kTimerCapped] = 1;
    __imp__sub_82771000(ctx, base);
    guest::StoreU32(base, timer + kTimerMode, mode);
    guest::StoreF64(base, timer + kTimerCap, cap);
    base[timer + kTimerCapped] = capped;
    return;
  }
  __imp__sub_82771000(ctx, base);
}

// D3D's SynchronizeToPresentationInterval, before the renderer's swap (r3 = device). The game
// asks for two vblanks.
REX_HOOK_RAW(sub_822E2048)
{
  const uint32_t interval = ctx.r3.u32 + kDeviceInterval;
  const uint32_t original = guest::LoadU32(base, interval);
  if (g_target_fps.load(std::memory_order_relaxed) > kConsoleFps)
  {
    guest::StoreU32(base, interval, 1);
  }
  __imp__sub_822E2048(ctx, base);
  guest::StoreU32(base, interval, original);
}

// One poll of D3D's wait for the GPU. The original spins and keeps a core at full load.
REX_HOOK_RAW(sub_822DAD40)
{
  __imp__sub_822DAD40(ctx, base);
  const timespec pause{0, 50'000};
  nanosleep(&pause, nullptr);
}
