#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/StreamedResource.hpp"
#include "haylen/io/PackageReader.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Resources whose loads arrive when the test lets their bytes come.
class StreamingTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kMegabyte = std::size_t{1024} * 1024;

    class Resource final : public StreamedResource {
      public:
        Resource(std::size_t whole, std::shared_ptr<const std::atomic<bool>> gate) : starts{Start{.level = 0, .bytes = whole}, Start{.level = 1, .bytes = whole / 4}, Start{.level = 2, .bytes = whole / 16}}, bytesArrive(std::move(gate)) {}

        void request() noexcept {
            requested = true;
        }
        [[nodiscard]] std::size_t getShown() const noexcept {
            return shown;
        }

        // The smallest levels that a frame showed since the last call.
        [[nodiscard]] std::size_t takeWorst() noexcept {
            return std::exchange(worst, shown);
        }

        [[nodiscard]] Kind getKind() const noexcept override {
            return Kind::Mesh;
        }
        [[nodiscard]] std::string_view getFile() const noexcept override {
            return "resource";
        }
        [[nodiscard]] std::span<const Start> getStarts() const noexcept override {
            return starts;
        }
        [[nodiscard]] std::shared_ptr<const void> hold() const noexcept override {
            return bytesArrive;
        }
        [[nodiscard]] std::optional<std::size_t> takeRequest(std::size_t) noexcept override {
            return std::exchange(requested, false) ? std::optional<std::size_t>(0) : std::nullopt;
        }
        [[nodiscard]] std::unique_ptr<Load> makeLoad(std::size_t) const override {
            return std::make_unique<Levels>(bytesArrive);
        }
        void show(Device&, std::size_t start, Load&) override {
            shown = start;
            worst = std::max(worst, start);
        }
        void showSmallest(Device&) override {
            shown = starts.size() - 1;
            worst = shown;
        }
        [[nodiscard]] bool restore(Device& device) override {
            showSmallest(device);
            return true;
        }

      private:
        class Levels final : public Load {
          public:
            explicit Levels(std::shared_ptr<const std::atomic<bool>> gate) noexcept : bytesArrive(std::move(gate)) {}

            void read() override {
                if (!*bytesArrive) {
                    throw io::PackageReader::Waiting("The bytes wait for the test.", 0);
                }
            }
            [[nodiscard]] bool isWaiting(std::uint64_t) const noexcept override {
                return !*bytesArrive;
            }
            void decode() override {}

          private:
            std::shared_ptr<const std::atomic<bool>> bytesArrive;
        };

        std::array<Start, 3> starts;
        std::shared_ptr<const std::atomic<bool>> bytesArrive;
        std::size_t shown = 2;
        std::size_t worst = 2;
        bool requested = false;
    };

    static void show(test::EngineFixture& app, std::initializer_list<Resource*> resources) {
        for (Resource* resource : resources) {
            resource->request();
        }

        app.frames(1);
    }
};

// One frame shows a second thing beside a large one, which has to shrink for it, and the next frames show the large one alone again, before the smaller levels arrived. The large one keeps what it holds, since a load that nobody needs anymore would blur it until its levels came back.
TEST_F(StreamingTest, KeepsTheLevelsThatOneCrowdedFrameAskedToShrink) {
    const auto bytesArrive = std::make_shared<std::atomic<bool>>(true);
    const auto wall = std::make_shared<Resource>(kMegabyte * 4, bytesArrive);
    const auto crate = std::make_shared<Resource>(kMegabyte * 2, bytesArrive);
    test::EngineFixture app;
    Device& device = app.engine().getGraphics();
    device.setStreamingBudget(kMegabyte * 11 / 2);
    device.addStreamedResource(wall);
    device.addStreamedResource(crate);
    // clang-format off
    ASSERT_TRUE(app.frameUntil([&] {
        wall->request();
        return wall->getShown() == 0;
    }));
    // clang-format on
    static_cast<void>(wall->takeWorst());

    *bytesArrive = false;
    show(app, {wall.get(), crate.get()});
    EXPECT_EQ(device.getStreaming().reduced, 1U);

    show(app, {wall.get()});
    *bytesArrive = true;
    // clang-format off
    ASSERT_TRUE(app.frameUntil([&] {
        wall->request();
        return device.getStreaming().loading == 0;
    }));
    // clang-format on
    EXPECT_EQ(wall->takeWorst(), 0U);
}

} // namespace haylen::graphics
