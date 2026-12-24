#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "TallyPlugin.h"
#include "gpu/NullDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "support/EngineFixture.hpp"
#include "support/FeatureViews3D.hpp"

namespace haylen::gpu {

// Draws an app through the device of the plugin `c-tally`, which is written in C and passes every call on to the null device under it.
class ContractDeviceTest : public ::testing::Test {
  protected:
    // What the null device recorded of a frame, one line for each pass, draw, write of a buffer and barrier, and what the plugin counted in that frame.
    struct Frame {
        std::vector<std::string> lines;
        std::size_t passes = 0;
        std::uint32_t countedPasses = 0;
        std::uint32_t countedCommits = 0;
    };

    // Plays the views of every feature of 3D until they rest, since the frames before that depend on when the workers finish, and returns the next frame.
    [[nodiscard]] static Frame play(const std::vector<core::AppPlugins::Entry>& plugins) {
        test::EngineFixture fixture({}, nullptr, {.appPlugins = plugins});
        if (!fixture.readShaders3D()) {
            ADD_FAILURE() << "The shader packages of 3D did not load.";
            return {};
        }

        fixture.device().getGpu().setRecordingDraws(true);
        fixture.device().getGpu().setRecordingWrites(true);
        test::FeatureViews3D views(fixture);
        for (const std::string& disagreement : views.findDisagreements()) {
            ADD_FAILURE() << disagreement;
        }

        EXPECT_TRUE(views.rest()) << "The views never came to rest.";
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        const HaylenObject tally = fixture.engine().findObject(core::Names::intern(TEST_TALLY_SERVICE));
        const auto* const counts = static_cast<const TestTallyTable*>(tally.table);
        const std::uint32_t passes = counts == nullptr ? 0 : counts->getPasses(tally.self);
        const std::uint32_t commits = counts == nullptr ? 0 : counts->getCommits(tally.self);
        fixture.frames(1);

        Frame frame = describe(fixture.device().getGpu());
        if (counts != nullptr) {
            EXPECT_EQ(counts->getAlive(tally.self), 1U);
            frame.countedPasses = counts->getPasses(tally.self) - passes;
            frame.countedCommits = counts->getCommits(tally.self) - commits;
        }

        return frame;
    }

    [[nodiscard]] static Frame describe(const NullDevice& device) {
        const NullDevice::FrameRecord& record = device.getLastFrame();
        Frame frame{.lines = {}, .passes = record.passes.size()};
        frame.lines.push_back(std::format("{} compute passes, {} dispatches, {} image writes of {} bytes, {} buffer writes, {} buffer copies, {} block copies, {} mipmap generations", record.computePasses, record.dispatches, record.imageWrites, record.imageWriteBytes, record.bufferWrites, record.bufferCopies, record.blockCopies, record.mipmapGenerations));
        for (const NullDevice::PassRecord& pass : record.passes) {
            const std::string_view format = pass.format ? core::EnumNames<PixelFormat>::name(*pass.format) : "none";
            frame.lines.push_back(std::format("Pass \"{}\" on surface {} with {} colors of {}, {} views, {} draws of {} instances, {} indirect, {} bundles, {} coarse, {} masks, {} references, clear {} {} {} {}", pass.groups, pass.surface, pass.colors, format, pass.views, pass.draws, pass.instances, pass.indirectDraws, pass.bundles, pass.coarseDraws, pass.masks.size(), pass.stencilReferences.size(), pass.clear.r, pass.clear.g, pass.clear.b, pass.clear.a));
        }

        for (const NullDevice::DrawRecord& draw : device.getLastDraws()) {
            std::string line = std::format("Draw of {} vertices and {} instances in {} {} {} {}", draw.vertices, draw.instances, draw.scissor.x, draw.scissor.y, draw.scissor.width, draw.scissor.height);
            for (const auto& [slot, bytes] : draw.uniforms) {
                line += std::format(", block {} of {} bytes", slot, bytes.size());
            }

            frame.lines.push_back(std::move(line));
        }

        for (const NullDevice::WrittenBuffer& write : device.getLastBufferWrites()) {
            frame.lines.push_back(std::format("Write of {} bytes into a buffer", write.bytes.size()));
        }

        for (const NullDevice::BarrierRecord& barrier : record.barriers) {
            frame.lines.push_back(std::format("Barrier of \"{}\"", barrier.resource));
        }

        return frame;
    }
};

// A plugin that wraps the device hears every pass of the engine, and the device under it does what it does without the plugin.
TEST_F(ContractDeviceTest, DrawsTheSameFrameThroughADeviceOfAPlugin) {
    const Frame plain = play({});
    const Frame wrapped = play({{.id = "c-tally", .entry = &haylen_plugin_c_tally_process, .scope = core::PluginDefinition::Scope::Process}});

    EXPECT_GT(plain.passes, 0U);
    EXPECT_EQ(wrapped.lines, plain.lines);
    EXPECT_EQ(wrapped.countedCommits, 1U);
    EXPECT_EQ(wrapped.countedPasses, wrapped.passes);
}

} // namespace haylen::gpu
