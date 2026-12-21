#include "haylen/core/FloatBuffer.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::core {

FloatBuffer::FloatBuffer(std::size_t count, float value) {
    if (count > kMaxSize) {
        throw std::invalid_argument("A float buffer holds at most " + std::to_string(kMaxSize) + " floats, and " + std::to_string(count) + " were asked for.");
    }

    view = varn::dataview::DataView::allocate(count * sizeof(float));
    values = floatsOf(view);
    fill(value);
}

FloatBuffer::FloatBuffer(varn::dataview::DataView source) : view(std::move(source)), values(floatsOf(view)) {}

std::span<float> FloatBuffer::floatsOf(const varn::dataview::DataView& source) {
    if (source.empty()) {
        throw std::invalid_argument("A float buffer needs a data view, and this one was released.");
    }
    if (source.size() % sizeof(float) != 0) {
        throw std::invalid_argument("A float buffer reads 4 bytes for each float, and a data view of " + std::to_string(source.size()) + " bytes holds no whole number of them.");
    }
    if (reinterpret_cast<std::uintptr_t>(source.data()) % alignof(float) != 0) {
        throw std::invalid_argument("A float buffer reads the floats of a data view in place, and the bytes of this one do not start where a float may.");
    }
    if (source.size() / sizeof(float) > kMaxSize) {
        throw std::invalid_argument("A float buffer holds at most " + std::to_string(kMaxSize) + " floats, and the data view holds more.");
    }

    return {reinterpret_cast<float*>(source.data()), source.size() / sizeof(float)};
}

float FloatBuffer::get(std::size_t index) const {
    if (index >= values.size()) {
        throw std::out_of_range("Float buffer index " + std::to_string(index) + " is past its size of " + std::to_string(values.size()) + ".");
    }

    return values[index];
}

void FloatBuffer::set(std::size_t index, float value) {
    if (index >= values.size()) {
        throw std::out_of_range("Float buffer index " + std::to_string(index) + " is past its size of " + std::to_string(values.size()) + ".");
    }

    values[index] = value;
}

void FloatBuffer::set(std::size_t first, std::span<const float> source) {
    if (first > values.size() || source.size() > values.size() - first) {
        throw std::out_of_range("Writing " + std::to_string(source.size()) + " values at " + std::to_string(first) + " goes past the float buffer size of " + std::to_string(values.size()) + ".");
    }

    std::ranges::copy(source, values.begin() + static_cast<std::ptrdiff_t>(first));
}

void FloatBuffer::fill(float value) noexcept {
    std::ranges::fill(values, value);
}

} // namespace haylen::core
