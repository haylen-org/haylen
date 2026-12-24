#pragma once

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

namespace haylen::graphics2d {

// The growth of the storage that the renderer and its builders clear and fill again every frame. A buffer that a frame outgrows grows to at least twice its capacity, so a frame that draws a little more than every frame before grows it once and leaves room for the frames after it. The renderer makes that room here before it appends, inserts, resizes or assigns past the capacity, because each standard library grows a vector by a factor of its own, and an assign or a range insert into a cleared vector grows it to the exact size of that frame alone.
class FrameStorage2D final {
  public:
    template <typename T> static void reserveFor(std::vector<T>& values, std::size_t needed) {
        if (needed > values.capacity()) {
            values.reserve(std::max(needed, values.capacity() * 2));
        }
    }

    template <typename T> static T& append(std::vector<T>& values, std::type_identity_t<T> value) {
        reserveFor(values, values.size() + 1);
        return values.emplace_back(std::move(value));
    }
};

} // namespace haylen::graphics2d
