#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation {

// Reads an input as the file of a state graph and plays what reads on a target that blends every tree and checks the weights of its leaves: it sets every parameter, fires every trigger, travels to the last state and updates the player through it.
class StateGraphFuzzer final {
  public:
    static int run(const std::uint8_t* data, std::size_t size) {
        const std::string_view input(reinterpret_cast<const char*>(data), size);
        try {
            const core::Json document = core::JsonReader::parse(input, "fuzz.animgraph");
            const auto graph = std::make_shared<const StateGraph>(StateGraph::parse(core::JsonReader(document, "fuzz.animgraph")));
            play(graph, size);
        } catch (const std::invalid_argument&) {}
        return 0;
    }

  private:
    // A target that holds every clip, each one second long times the length of its name, and that keeps the time of the clip it plays.
    class Target final : public StateGraphPlayer::Target {
      public:
        [[nodiscard]] bool hasClip(std::string_view) const override {
            return true;
        }
        [[nodiscard]] bool canBlend() const override {
            return true;
        }
        [[nodiscard]] float getDuration(std::string_view clip) const override {
            return static_cast<float>(clip.size());
        }
        [[nodiscard]] double getTime() const override {
            return elapsed;
        }
        [[nodiscard]] double getElapsed() const override {
            return elapsed;
        }
        [[nodiscard]] float getCycleDuration() const override {
            return getDuration(playing);
        }
        void play(const std::string& name, double share, const StateGraph::Fade&) override {
            playing = name;
            elapsed = share * static_cast<double>(getCycleDuration());
        }
        // The leaves that override the pose in an update share the weight of the trees, which is a share of the pose, while each leaf that adds takes a weight of its own.
        void blend(std::span<const BlendTree::Leaf> leaves, float weight) override {
            float total = 0.0F;
            for (const BlendTree::Leaf& leaf : leaves) {
                if (!(leaf.weight >= 0.0F && leaf.weight <= 1.0F)) {
                    throw std::logic_error("A leaf of a blend tree took a weight outside 0 to 1.");
                }
                total += leaf.additive ? 0.0F : leaf.weight;
            }
            if (!(weight >= 0.0F && weight <= 1.0F) || total > weight + 1.0e-3F) {
                throw std::logic_error("The leaves of a blend tree took more than the weight of their trees.");
            }
        }

      private:
        std::string playing;
        double elapsed = 0.0;
    };

    static void play(const std::shared_ptr<const StateGraph>& graph, std::size_t size) {
        StateGraphPlayer player(graph, std::make_shared<Target>());
        const float step = static_cast<float>(size % 7U) * 0.05F;
        for (const StateGraph::Parameter& parameter : graph->getParameters()) {
            switch (parameter.kind) {
            case StateGraph::Kind::Number:
                player.setNumber(parameter.name, step * 10.0F);
                break;
            case StateGraph::Kind::Boolean:
                player.setBoolean(parameter.name, true);
                break;
            case StateGraph::Kind::Vector:
                player.setVector(parameter.name, {step, -step});
                break;
            case StateGraph::Kind::Trigger:
                player.trigger(parameter.name);
                break;
            }
            player.update(step);
        }

        try {
            player.travel(graph->getStates().back().name);
        } catch (const std::invalid_argument&) {}
        for (int update = 0; update < 16; ++update) {
            player.update(step);
        }
    }
};

} // namespace haylen::animation

// The entry point libFuzzer calls with each input it generates, which must either read as a state graph that then plays, or fail with the error of a file that is not a valid state graph.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    return haylen::animation::StateGraphFuzzer::run(data, size);
}
