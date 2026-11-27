#pragma once

#include <array>
#include <cstddef>

namespace agrirover {
namespace drivers {

class OledLayout {
 public:
  static constexpr std::size_t kLines = 4u;
  static constexpr std::size_t kColumns = 21u;
  static constexpr std::size_t kBufferColumns = kColumns + 1u;  // NUL

  using Line = std::array<char, kBufferColumns>;
  using Frame = std::array<Line, kLines>;

  struct Telemetry {
    const char* lines[kLines] = {nullptr, nullptr, nullptr, nullptr};
  };

  static void render(const Telemetry& telemetry, Frame& frame) noexcept;
  static void render(const Telemetry& telemetry,
                     char (&buffer)[kLines][kBufferColumns]) noexcept;
  static void writeLine(char (&destination)[kBufferColumns],
                        const char* source) noexcept;
};

}  // namespace drivers
}  // namespace agrirover
