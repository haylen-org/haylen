#include "net/NetworkToolsPlugin.hpp"

#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "net/NetworkInspector.hpp"
#include "net/NetworkWindow.hpp"

namespace haylen::net {

void NetworkToolsPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net.tools");
    definition.setName("Tools of the network");
    definition.require(NetPlugin::kService, netObject, core::PluginDefinition::Need::Optional);
    definition.require(debug::DebugPlugin::kService, debugObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NetworkToolsPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void NetworkToolsPlugin::start(core::Engine& engine) {
    owner = &engine;
    net = engine.findService<NetPlugin>();
    debug::DebugPlugin* const tools = engine.findService<debug::DebugPlugin>();
    if (net == nullptr || tools == nullptr) {
        net = nullptr;
        return;
    }

    engine.getTypes().add<NetworkConditions>();
    static_cast<void>(tools->addWindow(std::make_shared<NetworkWindow>(*this), getLifetime()));
    static_cast<void>(tools->getInspector().addRoot(std::string(NetworkInspector::kName), std::make_shared<NetworkInspector>(*net, engine.getTypes()), getLifetime()));
    // clang-format off
    static_cast<void>(tools->getConsole().addCommand({
        .name = std::string(kCommand),
        .help = "Shows the connections of the match, simulates the network \"none\", \"wifi\", \"mobile\" or \"poor\", or the next one with \"next\", shows or hides the window of the network with \"window\", and starts or stops the recording of the match with \"record\".",
        .parameters = {{.kind = debug::Console::Kind::String, .optional = true}},
        .handler = [this](const core::Json& arguments) { return runCommand(arguments); },
    }, getLifetime()));
    // clang-format on
}

// The peers that the app destroyed as it stopped hand over their recordings before the ones that still play.
void NetworkToolsPlugin::stop(core::Engine&) {
    if (recording) {
        getWatch().update(getWatch().getTime());
        setRecording(false);
    }

    net = nullptr;
}

void NetworkToolsPlugin::beginFrame(core::Engine&, const core::Plugin::StageContext&) {
    if (recording) {
        startRecordings();
    }
}

PeerWatch& NetworkToolsPlugin::getWatch() const {
    return net->getPeerWatch();
}

void NetworkToolsPlugin::setRecording(bool value) {
    if (value == recording) {
        return;
    }

    if (value) {
        if (!owner->getStorage().isAvailable()) {
            throw std::runtime_error("The storage of the app is unavailable, so the recording of a match has no place to go.");
        }

        recording = true;
        startRecordings();
        return;
    }

    recording = false;
    PeerWatch& watch = getWatch();
    // clang-format off
    watch.forEachPeer([this, &watch](const PeerClient& peer) {
        if (watch.isRecording(peer)) {
            save(peer.getLocalPlayer(), watch.stopRecording(peer));
        }
    });
    // clang-format on
}

// A peer that the app records itself stays with the app.
void NetworkToolsPlugin::startRecordings() {
    PeerWatch& watch = getWatch();
    // clang-format off
    watch.forEachPeer([this, &watch](const PeerClient& peer) {
        if (!watch.isRecording(peer)) {
            const std::uint32_t player = peer.getLocalPlayer();
            watch.startRecording(peer, PeerWatch::kMaxRecording, [this, player](std::vector<std::byte> bytes) { save(player, std::move(bytes)); });
        }
    });
    // clang-format on
}

void NetworkToolsPlugin::save(std::uint32_t player, std::vector<std::byte> bytes) const {
    const std::string path = std::format("{}/{}-player-{}{}", kRecordingFolder, debug::DebugPlugin::makeCaptureName(), player, kRecordingExtension);
    const std::span<const std::uint8_t> written(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    // clang-format off
    static_cast<void>(owner->getStorage().writeAsync(path, {written.begin(), written.end()}, [path](const core::JobSystem::Result<std::monostate>& result) {
        if (result.isOk()) {
            core::Log::info("The recording of the match is the file \"{}\" of the storage of the app.", path);
        } else {
            core::Log::warning("The recording of the match could not be written: {}", result.error);
        }
    }));
    // clang-format on
}

std::string NetworkToolsPlugin::runCommand(const core::Json& arguments) {
    if (arguments.empty()) {
        return describeState();
    }

    const std::string& name = arguments[0].get_ref<const std::string&>();
    if (name == "window") {
        setWindowVisible(!windowVisible);
        return windowVisible ? "The window of the network shows." : "The window of the network is hidden.";
    }

    if (name == "record") {
        setRecording(!recording);
        return recording ? "The match is being recorded. Run \"network record\" again to stop." : "The recording stopped, and its files go to the folder \"match-recordings\" of the storage of the app.";
    }

    using Profile = NetworkConditions::Profile;
    std::optional<Profile> profile = core::EnumNames<Profile>::fromName(name);
    if (name == "next") {
        const std::size_t shown = static_cast<std::size_t>(getWatch().getConditions().findProfile().value_or(Profile::Poor));
        profile = static_cast<Profile>((shown + 1) % core::EnumNames<Profile>::kNames.size());
    }

    if (!profile) {
        throw std::invalid_argument(std::format("The network \"{}\" is unknown. Name \"none\", \"wifi\", \"mobile\", \"poor\", \"next\", \"window\" or \"record\".", name));
    }

    getWatch().setConditions(NetworkConditions::get(*profile));
    return *profile == Profile::None ? "The network simulates nothing." : std::format("The network simulates \"{}\", {}.", core::EnumNames<Profile>::name(*profile), describe(getWatch().getConditions()));
}

std::string NetworkToolsPlugin::describeState() const {
    const NetworkConditions& conditions = getWatch().getConditions();
    std::string text = conditions == NetworkConditions() ? std::string("The network simulates nothing.") : std::format("The network simulates {}.", describe(conditions));
    std::vector<PeerWatch::Connection> connections;
    getWatch().readConnections(connections);
    if (connections.empty()) {
        text += "\nNo player is connected.";
    }

    for (const PeerWatch::Connection& connection : connections) {
        text += std::format("\nPlayer {} to {}: {:.0f} ms, {:.0f} ms of jitter, {:.1f}% loss, {} sent, {} received, {}", connection.localPlayer, connection.player, connection.stats.roundTrip * 1000.0, connection.jitter * 1000.0, connection.stats.loss * 100.0F, formatRate(connection.sentRate), formatRate(connection.receivedRate), connection.stats.relayed ? "relayed" : "direct");
    }

    return text;
}

std::string NetworkToolsPlugin::describe(const NetworkConditions& conditions) {
    std::string text = std::format("{:.0f} ms of latency, up to {:.0f} ms of jitter, {:.3g}% loss", conditions.latency * 1000.0, conditions.jitter * 1000.0, conditions.loss * 100.0F);
    if (conditions.bandwidth > 0) {
        text += std::format(" and {}", formatRate(static_cast<double>(conditions.bandwidth)));
    }

    return text;
}

std::string NetworkToolsPlugin::formatRate(double bytes) {
    if (bytes >= 1'000'000.0) {
        return std::format("{:.1f} MB/s", bytes / 1'000'000.0);
    }

    return bytes >= 1000.0 ? std::format("{:.1f} KB/s", bytes / 1000.0) : std::format("{:.0f} B/s", bytes);
}

} // namespace haylen::net
