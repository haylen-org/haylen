#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

struct lua_State;

namespace haylen::graphics {
class GpuAlgorithms;
} // namespace haylen::graphics

namespace haylen::lua {
class Options;
} // namespace haylen::lua

namespace haylen::lua::graphics {

// Binds the algorithms over storage buffers of `haylen.graphics`: `sortBuffer`, `scanBuffer`, `reduceBuffer`, `compactBuffer` and `histogramBuffer`, and `bufferAlgorithmsReady`, which tells whether their programs compiled, which raise the code `unsupported` on a device that runs none of them.
class GpuAlgorithmsBinding final {
  public:
    static int sortBuffer(lua_State* L);
    static int scanBuffer(lua_State* L);
    static int reduceBuffer(lua_State* L);
    static int compactBuffer(lua_State* L);
    static int histogramBuffer(lua_State* L);
    static int bufferAlgorithmsReady(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kSortFields{"values", "count", "method", "type", "descending", "bits", "keyCount", "starts"};
    static constexpr std::array<std::string_view, 4> kScanFields{"target", "count", "type", "inclusive"};
    static constexpr std::array<std::string_view, 4> kReduceFields{"count", "type", "operation", "offset"};
    static constexpr std::array<std::string_view, 4> kCompactFields{"source", "count", "counter", "counterOffset"};
    static constexpr std::array<std::string_view, 5> kHistogramFields{"count", "type", "minimum", "maximum", "bins"};

    [[nodiscard]] static haylen::graphics::GpuAlgorithms& getAlgorithms(lua_State* L);

    // Reads a count or an offset that the options may leave out, and throws `std::invalid_argument` for one below 0.
    static void readSize(const lua::Options& fields, const char* name, std::optional<std::size_t>& value);
};

} // namespace haylen::lua::graphics
