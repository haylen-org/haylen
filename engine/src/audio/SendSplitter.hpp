#pragma once

#include <miniaudio.h>

#include <cstdint>

namespace haylen::audio {

// The node of a voice that sends to other buses, which copies what the effects of the voice give it to one output for the bus of the voice and one for each send, each output at its own volume. The audio thread follows a change of a volume or of a destination from its next block.
class SendSplitter final {
  public:
    // Throws `std::runtime_error` when the node cannot be made.
    SendSplitter(ma_node_graph& graph, std::uint32_t channels, std::uint32_t outputCount);
    ~SendSplitter();

    SendSplitter(const SendSplitter&) = delete;
    SendSplitter& operator=(const SendSplitter&) = delete;

    [[nodiscard]] ma_node* get() noexcept {
        return &node;
    }
    [[nodiscard]] std::uint32_t getOutputCount() const noexcept {
        return outputs;
    }

    // Feeds the destination from the output at the volume.
    void attach(std::uint32_t output, ma_node* destination, float volume);
    void setVolume(std::uint32_t output, float volume) noexcept;

  private:
    ma_splitter_node node{};
    std::uint32_t outputs;
};

} // namespace haylen::audio
