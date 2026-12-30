#include "audio/BusTap.hpp"

#include <algorithm>
#include <cstddef>

namespace haylen::audio {

BusTap::BusTap(ma_node_graph& graph, TapSet& set, Mixer::BusId bus, std::uint32_t count) : taps(set), source(bus), channels(count), graphNode(graph, *this, count) {}

void BusTap::setDestination(ma_node* value) noexcept {
    ma_node_attach_output_bus(getNode(), 0, value, 0);
}

void BusTap::prepare(std::uint32_t, std::uint32_t) {}

void BusTap::process(const float* input, float* output, std::uint32_t frames) noexcept {
    std::copy_n(input, static_cast<std::size_t>(frames) * channels, output);
    taps.deliver(source, output, frames);
}

} // namespace haylen::audio
