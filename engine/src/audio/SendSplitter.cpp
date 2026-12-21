#include "audio/SendSplitter.hpp"

#include <stdexcept>

namespace haylen::audio {

SendSplitter::SendSplitter(ma_node_graph& graph, std::uint32_t channels, std::uint32_t outputCount) : outputs(outputCount) {
    ma_splitter_node_config config = ma_splitter_node_config_init(channels);
    config.outputBusCount = outputCount;
    if (ma_splitter_node_init(&graph, &config, nullptr, &node) != MA_SUCCESS) {
        throw std::runtime_error("The sends of a voice could not be made.");
    }
}

SendSplitter::~SendSplitter() {
    ma_splitter_node_uninit(&node, nullptr);
}

void SendSplitter::attach(std::uint32_t output, ma_node* destination, float volume) {
    ma_node_attach_output_bus(&node, output, destination, 0);
    setVolume(output, volume);
}

void SendSplitter::setVolume(std::uint32_t output, float volume) noexcept {
    ma_node_set_output_bus_volume(&node, output, volume);
}

} // namespace haylen::audio
