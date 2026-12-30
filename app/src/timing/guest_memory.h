// From BodycountRecomp (c) 2026 Nikolai Gorb, MIT license (LICENSES/BodycountRecomp.txt), adapted to ReXGlue 0.16.
// guest_memory.h - Big-endian guest memory access for the hooks
#pragma once

#include <bit>
#include <cstdint>

#include <cstring>

namespace bodycount::guest
{
  template <typename T>
  T LoadSwapped(const uint8_t *at)
  {
    T value;
    std::memcpy(&value, at, sizeof value);
    return std::byteswap(value);
  }

  template <typename T>
  void StoreSwapped(uint8_t *at, T value)
  {
    value = std::byteswap(value);
    std::memcpy(at, &value, sizeof value);
  }

  inline uint32_t LoadU32(const uint8_t *base, uint32_t address)
  {
    return LoadSwapped<uint32_t>(base + address);
  }

  inline void StoreU32(uint8_t *base, uint32_t address, uint32_t value)
  {
    StoreSwapped<uint32_t>(base + address, value);
  }

  inline float LoadF32(const uint8_t *base, uint32_t address)
  {
    return std::bit_cast<float>(LoadU32(base, address));
  }

  inline void StoreF32(uint8_t *base, uint32_t address, float value)
  {
    StoreU32(base, address, std::bit_cast<uint32_t>(value));
  }

  inline double LoadF64(const uint8_t *base, uint32_t address)
  {
    return std::bit_cast<double>(LoadSwapped<uint64_t>(base + address));
  }

  inline void StoreF64(uint8_t *base, uint32_t address, double value)
  {
    StoreSwapped<uint64_t>(base + address, std::bit_cast<uint64_t>(value));
  }
} // namespace bodycount::guest
