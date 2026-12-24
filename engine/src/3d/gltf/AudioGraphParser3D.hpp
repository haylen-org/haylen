#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/3d/gltf/GltfAudioGraph3D.hpp"
#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Reads one audio graph of `KHR_audio_graph` from the JSON of a glTF file and checks every rule that the extension sets it: the parameters of its nodes, the ports of its links and that no path comes back to its start.
class AudioGraphParser3D final {
  public:
    // The most nodes and links of one graph, which bound the work of a block of its sound.
    static constexpr std::size_t kMaxNodes = 256;
    static constexpr std::size_t kMaxLinks = 4096;

    // The most samples that the curve of a waveshaper holds.
    static constexpr std::size_t kMaxCurve = 65536;

    // The counts of the audio sources and emitters of the document, which the links of the graph name.
    struct Counts {
        std::size_t sources = 0;
        std::size_t emitters = 0;
    };

    // A graph that breaks a rule comes back with only its name and the sentence that says which one.
    [[nodiscard]] static GltfAudioGraph3D parse(const core::Json& graph, const Counts& counts);

  private:
    void readNodes(const core::Json& object);
    static void readParameters(const core::Json& parameters, const std::string& owner, audio::SoundGraph::Node& node);
    static void readCurve(const core::Json& parameters, const std::string& owner, audio::SoundGraph::Node& node);
    void readConnections(const core::Json& object);
    void readBindings(const core::Json& object, const Counts& counts);

    // Follows the connections from the nodes that nothing feeds, and fails when some nodes are never reached with all of their inputs, since they feed each other.
    void requireOrder() const;

    // An end of a link, whose index may not pass the ports that its node has.
    [[nodiscard]] audio::SoundGraph::Port readPort(const core::Json& object, std::string_view key, const std::string& owner) const;

    [[nodiscard]] static const core::Json* findList(const core::Json& object, std::string_view key, std::size_t limit);
    [[nodiscard]] static const core::Json& requireObject(const core::Json& object, std::string_view key, const std::string& owner);
    [[nodiscard]] static std::size_t readIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count);

    // A number of at least `minimum`, or the fallback without the key, which a parameter without a default has none of.
    [[nodiscard]] static float readNumber(const core::Json& object, std::string_view key, const std::string& owner, std::optional<float> fallback, std::optional<float> minimum, std::optional<float> maximum = std::nullopt);

    // A value of an enum by the names of `Names`, or the fallback without the key, which a parameter without a default has none of.
    template <typename Names, typename Value> [[nodiscard]] static Value readName(const core::Json& object, std::string_view key, const std::string& owner, std::optional<Value> fallback);
    [[noreturn]] static void fail(const std::string& sentence);

    audio::SoundGraph data{};
};

} // namespace haylen::gltf
