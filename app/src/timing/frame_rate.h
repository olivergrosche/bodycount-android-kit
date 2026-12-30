// From BodycountRecomp (c) 2026 Nikolai Gorb, MIT license (LICENSES/BodycountRecomp.txt), adapted to ReXGlue 0.16.
#pragma once

#include <cstdint>

namespace bodycount::timing
{
  constexpr int32_t kConsoleFps = 30;
  constexpr int32_t kMaxFps = 240;

  // The game's step of this frame, in seconds and in the console's steps of 1/30 s.
  float GameDt();
  float ConsoleSteps();
} // namespace bodycount::timing
