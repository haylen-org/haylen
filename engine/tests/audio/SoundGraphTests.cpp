#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <utility>
#include <vector>

#include "audio/SoundGraphRenderer.hpp"
#include "audio/SoundGraphSet.hpp"
#include "audio/SoundGraphState.hpp"
#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::audio {

class SoundGraphTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kRate = 48000;
    static constexpr float kCutoff = 1000.0F;

    // The level that a sine of a frequency keeps after a filter at `kCutoff`, alone or summed with the sine itself.
    struct FilterCase {
        SoundGraph::Kind kind = SoundGraph::Kind::Lowpass;
        float frequency = kCutoff;
        float qualityFactor = 1.0F;
        float gain = 0.0F;
        bool summed = false;
        float level = 1.0F;
    };

    // Feeds a sine through the filter of the case into the one emitter of a set and returns the amplitude of what it hears once the filter settled.
    [[nodiscard]] static float measure(const FilterCase& tested) {
        SoundGraph graph;
        graph.nodes.push_back({.kind = SoundGraph::Kind::Oscillator, .frequency = tested.frequency});
        graph.nodes.push_back({.kind = tested.kind, .frequency = kCutoff, .qualityFactor = tested.qualityFactor, .gain = tested.gain});
        graph.connections.push_back({.from = {.node = 0}, .to = {.node = 1}});
        graph.outputs.push_back({.from = {.node = 1}, .emitter = 0});
        if (tested.summed) {
            graph.outputs.push_back({.from = {.node = 0}, .emitter = 0});
        }

        const auto set = std::make_shared<SoundGraphSet>();
        set->emitters.emplace_back();
        set->graphs.push_back(std::move(graph));
        SoundGraphState state(set);
        SoundGraphRenderer renderer(*set, 0, kRate);

        // Every frequency of the table has a whole number of periods in the last tenth of a second.
        std::vector<float> heard;
        std::vector<float> block(SoundGraphRenderer::kBlockFrames);
        while (heard.size() < kRate / 5) {
            EXPECT_TRUE(renderer.render(state, block));
            heard.insert(heard.end(), block.begin(), block.end());
        }

        const auto settled = heard.begin() + kRate / 10;
        const double power = std::inner_product(settled, settled + kRate / 10, settled, 0.0) / (kRate / 10.0);
        return static_cast<float>(std::sqrt(2.0 * power));
    }
};

TEST_F(SoundGraphTest, FiltersShapeWhatFeedsAnEmitter) {
    using Kind = SoundGraph::Kind;
    static constexpr std::array<FilterCase, 14> kCases{{
        {.kind = Kind::Lowpass, .frequency = 50.0F, .level = 1.0F},
        {.kind = Kind::Lowpass, .qualityFactor = 2.0F, .level = 2.0F},
        {.kind = Kind::Highpass, .frequency = 50.0F, .level = 0.0025F},
        {.kind = Kind::Highpass, .qualityFactor = 2.0F, .level = 2.0F},
        {.kind = Kind::Bandpass, .qualityFactor = 4.0F, .level = 1.0F},
        {.kind = Kind::Bandpass, .frequency = 100.0F, .qualityFactor = 4.0F, .level = 0.025F},
        {.kind = Kind::Notch, .level = 0.0F},
        {.kind = Kind::Peak, .gain = 6.0F, .level = 1.995F},
        {.kind = Kind::LowShelf, .frequency = 50.0F, .gain = 6.0F, .level = 1.995F},
        {.kind = Kind::LowShelf, .frequency = 15000.0F, .gain = 6.0F, .level = 1.0F},
        {.kind = Kind::HighShelf, .frequency = 15000.0F, .gain = -6.0F, .level = 0.501F},
        {.kind = Kind::Allpass, .frequency = 300.0F, .level = 1.0F},
        {.kind = Kind::Allpass, .summed = true, .level = 0.0F},
        {.kind = Kind::Allpass, .frequency = 10.0F, .summed = true, .level = 2.0F},
    }};

    for (const FilterCase& tested : kCases) {
        SCOPED_TRACE(core::EnumNames<Kind>::name(tested.kind));
        EXPECT_NEAR(measure(tested), tested.level, 0.01F) << "At " << tested.frequency << " hertz.";
    }
}

} // namespace haylen::audio
