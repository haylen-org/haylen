#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/TimelinePlayer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/nodes/ComponentTypes.hpp"

namespace haylen::animation3d {

// Reads an input as a `.timeline` file and plays what reads on a tree that holds the nodes that its camera cuts and the tracks of the transforms and the visibility of nodes name: it plays the sequence in steps in every loop mode, sets times across it and plays it backward. Each read may fail only as a file that is not a valid timeline, and each player only as a timeline that names something the tree lacks, such as an animator or a component.
class TimelineFuzzer final {
  public:
    static int run(const std::uint8_t* data, std::size_t size) {
        const std::string_view input(reinterpret_cast<const char*>(data), size);
        try {
            const core::Json document = core::JsonReader::parse(input, "fuzz.timeline");
            const auto timeline = std::make_shared<const Timeline3D>(Timeline3D::read(core::JsonReader(document, "fuzz.timeline")));
            play(timeline, size);
        } catch (const std::invalid_argument&) {}
        return 0;
    }

  private:
    // The fuzzer builds at most this many nodes, so a path of many names leaves its node out and the player refuses it.
    static constexpr std::size_t kMaxNodes = 256;

    static void play(const std::shared_ptr<const Timeline3D>& timeline, std::size_t size) {
        const std::shared_ptr<nodes3d::NodeTree3D> tree = nodes3d::NodeTree3D::create();
        const nodes3d::Node3D root = tree->add({.name = "Root"});
        std::size_t count = 0;
        for (const Timeline3D::CameraCut& cut : timeline->getCameras()) {
            addPath(root, cut.node, count);
        }
        for (const Timeline3D::PropertyTrack& track : timeline->getProperties()) {
            addPath(root, track.node, count);
        }

        const nodes::ComponentTypes types;
        const float step = static_cast<float>(size % 11U) * 0.05F;
        for (const animation::Loop loop : {animation::Loop::Once, animation::Loop::Loop, animation::Loop::PingPong}) {
            TimelinePlayer3D player(timeline, root, types, {.loop = loop});
            for (int update = 0; update < 32; ++update) {
                player.update(step);
                static_cast<void>(player.getCamera());
            }

            player.setTime(timeline->getDuration() * 0.5F);
            player.setSpeed(-1.0F);
            player.play();
            for (int update = 0; update < 32; ++update) {
                player.update(step);
            }
            player.stop();
        }
    }

    // Adds the nodes of a path of names under the root that the tree lacks, while the fuzzer holds fewer than `kMaxNodes` nodes.
    static void addPath(const nodes3d::Node3D& root, std::string_view path, std::size_t& count) {
        nodes3d::Node3D parent = root;
        std::size_t begin = 0;
        while (!path.empty() && begin <= path.size() && count < kMaxNodes) {
            const std::size_t end = std::min(path.find('/', begin), path.size());
            const std::string name(path.substr(begin, end - begin));
            const nodes::Node found = parent.find(name);
            if (found.isValid()) {
                parent = nodes3d::Node3D::from(found);
            } else {
                parent = parent.add({.name = name});
                ++count;
            }
            begin = end + 1;
        }
    }
};

} // namespace haylen::animation3d

// The entry point libFuzzer calls with each input it generates, which must either read as a timeline that then plays, or fail with the error of a file that is not a valid timeline or of a timeline that names what the tree lacks.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    return haylen::animation3d::TimelineFuzzer::run(data, size);
}
