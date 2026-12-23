#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "3d/graphics/QualityController3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/QualityAdaptation3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/platform/ThermalState.hpp"

namespace haylen::graphics3d {

class QualityController3DTest : public ::testing::Test {
  protected:
    using Step = QualityAdaptation3D::Step;
    using Reason = QualityAdaptation3D::Reason;

    // A GPU whose frames take a time of their own, a time that grows with the pixels and the times of the shadows of the local lights and of the sun, which grow with their texels, and that tells the time of a frame three frames after it drew.
    struct Gpu {
        double fixed = 0.0;
        double pixels = 0.0;
        double localShadows = 0.0;
        double sunShadows = 0.0;
        std::vector<double> times{};

        [[nodiscard]] double getTime(const QualityController3D& quality) const {
            const QualityAdaptation3D adaptation = quality.getAdaptation();
            const double local = adaptation.localShadowScale * adaptation.localShadowScale;
            const double sun = adaptation.sunShadowScale * adaptation.sunShadowScale;
            return fixed + (pixels * adaptation.resolutionScale * adaptation.resolutionScale) + (localShadows * local) + (sunShadows * sun);
        }

        // Draws frames and returns the kinds of the steps and the scales of the views as they changed.
        std::vector<std::string> draw(QualityController3D& quality, int frames, const QualityController3D::Uses& uses) {
            std::vector<std::string> changes;
            for (int frame = 0; frame < frames; ++frame) {
                times.push_back(getTime(quality));
                if (times.size() <= kLate) {
                    continue;
                }

                const std::string before = describe(quality);
                quality.addFrame({.seconds = times[times.size() - 1 - kLate], .frame = times.size() - kLate}, kInterval, uses);
                if (const std::string after = describe(quality); after != before) {
                    changes.push_back(after);
                }
            }

            return changes;
        }

        [[nodiscard]] static std::string describe(const QualityController3D& quality) {
            const QualityAdaptation3D adaptation = quality.getAdaptation();
            const int percent = static_cast<int>(adaptation.resolutionScale * 100.0F + 0.5F);
            return std::string(core::EnumNames<Step>::name(adaptation.step)) + " " + std::to_string(percent);
        }
    };

    static constexpr std::size_t kLate = 3;
    static constexpr double kInterval = 0.02;
    static constexpr QualityController3D::Uses kEverything{.reflectionProbes = true, .localShadows = true, .sunShadows = true};

    QualityController3D controller;
};

TEST_F(QualityController3DTest, SettlesUnderItsBudgetAndComesBackOnceTheLoadLeaves) {
    controller.start(Quality3D::Adaptive{.budget = 0.010F, .minimumScale = 0.4F});
    Gpu gpu{.fixed = 0.002, .pixels = 0.014};
    gpu.draw(controller, 100, {});
    EXPECT_LE(gpu.getTime(controller), 0.010);
    EXPECT_EQ(controller.getAdaptation().reason, Reason::GpuTime);

    // The scale climbs to the largest one with room and then holds still, so the images of the views are not made over and over.
    gpu.draw(controller, 400, {});
    EXPECT_GT(gpu.getTime(controller), 0.007);
    EXPECT_TRUE(gpu.draw(controller, 400, {}).empty());

    gpu.pixels = 0.004;
    gpu.draw(controller, 1000, {});
    EXPECT_EQ(controller.getAdaptation().step, Step::None);
    EXPECT_EQ(controller.getAdaptation().reason, Reason::None);
    EXPECT_EQ(controller.getAdaptation().resolutionScale, 1.0F);
}

TEST_F(QualityController3DTest, KeepsTheQualityThroughASpikeAndStopsAtItsSmallestScale) {
    controller.start(Quality3D::Adaptive{.minimumScale = 0.4F});
    for (std::uint64_t frame = 1; frame <= 60; ++frame) {
        controller.addFrame({.seconds = frame % 3 == 0 ? 0.010 : 0.060, .frame = frame}, kInterval, {});
    }
    EXPECT_EQ(controller.getAdaptation().step, Step::None);

    // A spike that stays the last time of the GPU for several frames of the app is one slow frame.
    for (int repeated = 0; repeated < 10; ++repeated) {
        controller.addFrame({.seconds = 0.060, .frame = 61}, kInterval, {});
    }
    EXPECT_EQ(controller.getAdaptation().step, Step::None);

    // Without a budget of its own, a frame may take nine tenths of the time between two frames.
    Gpu fitting{.pixels = 0.0175};
    EXPECT_TRUE(fitting.draw(controller, 100, {}).empty());

    Gpu heavy{.fixed = 0.05, .pixels = 0.05};
    heavy.draw(controller, 200, {});
    EXPECT_FLOAT_EQ(controller.getAdaptation().resolutionScale, 0.4F);

    controller.start(std::nullopt);
    EXPECT_EQ(controller.getAdaptation().step, Step::None);
}

// The steps come in the order in which a person sees them least, a step that would change nothing or that the options leave out is passed over, and the views keep four fifths of their size until the other steps were taken, or fall straight to the size that fits when there is no other step.
TEST_F(QualityController3DTest, TakesItsStepsInOrderAndPassesOverThoseThatChangeNothing) {
    struct Case {
        Quality3D::Adaptive options;
        QualityController3D::Uses uses;
        std::vector<std::string> changes;
    };

    const std::vector<Case> cases{
        {{}, kEverything, {"resolution 80", "reflectionProbes 80", "localShadows 80", "sunShadows 80", "resolution 50"}}, {{}, {.sunShadows = true}, {"resolution 80", "sunShadows 80", "resolution 50"}}, {{}, {.clouds = true, .sunShadows = true}, {"resolution 80", "clouds 80", "sunShadows 80", "resolution 50"}}, {{.shadows = false, .probes = false}, kEverything, {"resolution 50"}}, {{}, {}, {"resolution 50"}}, {{.minimumScale = 0.9F}, kEverything, {"resolution 90", "reflectionProbes 90", "localShadows 90", "sunShadows 90"}}, {{.resolution = false}, kEverything, {"reflectionProbes 100", "localShadows 100", "sunShadows 100"}},
    };
    for (const Case& given : cases) {
        QualityController3D fresh;
        fresh.start(given.options);
        Gpu gpu{.fixed = 0.1};
        const std::vector<std::string> changes = gpu.draw(fresh, 200, given.uses);
        EXPECT_EQ(changes, given.changes) << given.changes.back();
    }
}

// The shadows cost more than the room that their step left, so giving it back never fits, and each try waits twice as long as the one before.
TEST_F(QualityController3DTest, WaitsLongerAfterEachStepGivenBackThatDidNotFit) {
    controller.start(Quality3D::Adaptive{.budget = 0.010F, .resolution = false, .probes = false});
    Gpu gpu{.fixed = 0.004, .localShadows = 0.0075};
    const QualityController3D::Uses uses{.localShadows = true};
    EXPECT_EQ(gpu.draw(controller, 20, uses), (std::vector<std::string>{"localShadows 100"}));

    std::vector<int> waits;
    int waited = 0;
    for (int frame = 0; frame < 2000; ++frame) {
        ++waited;
        for (const std::string& change : gpu.draw(controller, 1, uses)) {
            if (change == "none 100") {
                waits.push_back(waited);
            }

            waited = 0;
        }
    }

    ASSERT_GE(waits.size(), 4U);
    for (std::size_t index = 1; index < waits.size(); ++index) {
        EXPECT_GT(waits[index], waits[index - 1] * 3 / 2) << index;
    }
}

// A hot device and one that saves power keep a smaller part of the budget, which their options leave out, while a load past the whole budget stays the reason.
TEST_F(QualityController3DTest, KeepsASmallerPartOfTheBudgetOnAHotDevice) {
    struct Case {
        platform::ThermalState thermal;
        bool powerSaving;
        Quality3D::Adaptive options;
        double seconds;
        Reason reason;
    };

    const Quality3D::Adaptive deaf{.budget = 0.010F, .thermal = false, .powerSaving = false};
    const std::vector<Case> cases{
        {platform::ThermalState::Fair, false, {.budget = 0.010F}, 0.009, Reason::None}, {platform::ThermalState::Serious, false, {.budget = 0.010F}, 0.009, Reason::Thermal}, {platform::ThermalState::Critical, true, {.budget = 0.010F}, 0.007, Reason::Thermal}, {platform::ThermalState::Unknown, true, {.budget = 0.010F}, 0.009, Reason::PowerSaving}, {platform::ThermalState::Critical, true, deaf, 0.009, Reason::None}, {platform::ThermalState::Critical, false, {.budget = 0.010F}, 0.012, Reason::GpuTime},
    };
    for (const Case& given : cases) {
        QualityController3D fresh;
        fresh.start(given.options);
        fresh.setHeat(given.thermal, given.powerSaving);
        for (std::uint64_t frame = 1; frame <= 4; ++frame) {
            fresh.addFrame({.seconds = given.seconds, .frame = frame}, kInterval, {});
        }
        EXPECT_EQ(fresh.getAdaptation().reason, given.reason) << given.seconds;
    }
}

TEST_F(QualityController3DTest, FollowsTheHeatAloneWithoutTheTimeOfTheGpu) {
    controller.start(Quality3D::Adaptive{});
    controller.followHeat();
    EXPECT_EQ(Gpu::describe(controller), "none 100");

    controller.setHeat(platform::ThermalState::Serious, false);
    controller.followHeat();
    EXPECT_EQ(Gpu::describe(controller), "reflectionProbes 80");
    EXPECT_EQ(controller.getAdaptation().localShadowScale, 1.0F);

    controller.setHeat(platform::ThermalState::Critical, true);
    controller.followHeat();
    EXPECT_EQ(Gpu::describe(controller), "resolution 50");
    EXPECT_EQ(controller.getAdaptation().sunShadowScale, 0.5F);
    EXPECT_EQ(controller.getAdaptation().reason, Reason::Thermal);

    controller.setHeat(platform::ThermalState::Nominal, false);
    controller.followHeat();
    EXPECT_EQ(Gpu::describe(controller), "none 100");
}

} // namespace haylen::graphics3d
