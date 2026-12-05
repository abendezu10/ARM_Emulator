#pragma once

#include <cstdint>

namespace MemoryMap {
  namespace SRAM {
    constexpr std::uint32_t BASE_ADDR = 0x20000000U;
    constexpr std::uint32_t END_ADDR  = 0x20017FFFU;
  }

  namespace Flash {
    constexpr std::uint32_t BASE_ADDR = 0x08000000U;
    constexpr std::uint32_t END_ADDR  = 0x0807FFFFU;
  }

  namespace GPIO{
    constexpr std::uint32_t BASE_ADDR = 0x40020000U;
    constexpr std::uint32_t END_ADDR  = 0x40021FFFU;
  }
}
