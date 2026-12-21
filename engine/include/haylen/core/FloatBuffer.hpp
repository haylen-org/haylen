#pragma once

#include <cstddef>
#include <span>

#include "varn/dataview/DataView.h"

namespace haylen::core {

// A fixed number of floats over a Varn data view, which Lua, C++ and the native code of plugins share without copying. Scripts fill it through index access and bulk sets, bulk APIs such as sprite batches, `drawBatch` and physics read and write it in place, so thousands of sprites or bodies change without a Lua table for each one, and its view travels through the bridge as any data view does.
class FloatBuffer final {
  public:
    // The most floats of a buffer, 256 MiB of them.
    static constexpr std::size_t kMaxSize = std::size_t{1} << 26;

    // Allocates a view of `count` floats. Throws `std::invalid_argument` past `kMaxSize`.
    explicit FloatBuffer(std::size_t count, float value = 0.0F);

    // Reads the floats of a view that another part made, such as the frame of a plugin, without copying them. Throws `std::invalid_argument` for an empty view, a size that is no whole number of floats or bytes that do not start where a float may.
    explicit FloatBuffer(varn::dataview::DataView source);

    [[nodiscard]] std::size_t size() const noexcept {
        return values.size();
    }

    // Both throw `std::out_of_range` for an index past the end.
    [[nodiscard]] float get(std::size_t index) const;
    void set(std::size_t index, float value);

    // Copies the values in from the index on. Throws `std::out_of_range` when they do not fit.
    void set(std::size_t first, std::span<const float> source);
    void fill(float value) noexcept;

    [[nodiscard]] std::span<float> getValues() noexcept {
        return values;
    }
    [[nodiscard]] std::span<const float> getValues() const noexcept {
        return values;
    }
    [[nodiscard]] const varn::dataview::DataView& getView() const noexcept {
        return view;
    }

  private:
    [[nodiscard]] static std::span<float> floatsOf(const varn::dataview::DataView& source);

    varn::dataview::DataView view;
    std::span<float> values;
};

} // namespace haylen::core
