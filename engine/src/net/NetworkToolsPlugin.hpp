#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/PeerWatch.hpp"

namespace haylen::net {

class NetPlugin;

// The tools of a match in the debug tools: the window `Network` with the connection to every player, the simulated network and the recording, the console command `network` that reaches all of it, and the root `network` of the inspector with the objects of the replicators. An app without the debug tools or without the network has none of them.
class NetworkToolsPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kCommand = "network";
    static constexpr std::string_view kRecordingFolder = "match-recordings";
    static constexpr std::string_view kRecordingExtension = ".match";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Starts the recording of the peers that the app opened while the tool records.
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] PeerWatch& getWatch() const;

    void setWindowVisible(bool value) noexcept {
        windowVisible = value;
    }
    [[nodiscard]] bool isWindowVisible() const noexcept {
        return windowVisible;
    }

    // Records every peer of the app, the ones that it opens later included, until the recording stops or the peer leaves its match, and writes each one as a file of the folder `match-recordings` of the storage of the app. Throws `std::runtime_error` while the storage of the app is unavailable.
    void setRecording(bool value);
    [[nodiscard]] bool isRecording() const noexcept {
        return recording;
    }

    // Says what a simulated network does to the messages, such as `40 ms of latency, up to 30 ms of jitter, 1% loss and 500 KB/s`.
    [[nodiscard]] static std::string describe(const NetworkConditions& conditions);

    // Writes a rate of bytes, such as `12.5 KB/s`.
    [[nodiscard]] static std::string formatRate(double bytes);

  private:
    [[nodiscard]] std::string runCommand(const core::Json& arguments);
    [[nodiscard]] std::string describeState() const;
    void startRecordings();
    void save(std::uint32_t player, std::vector<std::byte> bytes);

    HaylenObject netObject{};
    HaylenObject debugObject{};
    core::Engine* owner = nullptr;
    NetPlugin* net = nullptr;
    bool windowVisible = false;
    bool recording = false;

    // The recordings that stop together share a time, so their count tells their files apart.
    std::uint32_t savedRecordings = 0;
};

} // namespace haylen::net
