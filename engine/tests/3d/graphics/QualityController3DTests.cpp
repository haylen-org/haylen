#include <algorithm>
#include <array>
#include <cmath>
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

        // Whether the GPU lowers its clock while it has room, so a frame takes most of the interval whatever it draws.
        bool lowersClock = false;

        // The share that every fifth frame takes longer, as in a scene that moves.
        double sway = 0.0;

        // The seconds that a frame should fit in and those between two refreshes of the display, the time by which the work lies behind the pace of the frames, and the frames that came late.
        double interval = kInterval;
        double refresh = kInterval;
        double behind = 0.0;
        int late = 0;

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
                const double work = getTime(quality) * (frame % 5 == 0 ? 1.0 + sway : 1.0);
                times.push_back(lowersClock ? std::max(work, interval * (frame % 50 < 5 ? 0.98 : 0.85)) : work);
                behind = std::max(behind + work - interval, 0.0);
                const bool misses = behind >= refresh;
                behind -= misses ? refresh : 0.0;
                late += misses ? 1 : 0;
                if (times.size() <= kLate) {
                    continue;
                }

                const std::string before = describe(quality);
                quality.addFrame({.seconds = times[times.size() - 1 - kLate], .frame = times.size() - kLate}, interval, misses ? interval + refresh : interval, uses);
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

    // A device that does not measure its GPU, such as a page of a phone. Its display shows a frame at a refresh alone, so a frame that takes a little too long comes a whole refresh late.
    struct Unmeasured {
        double fixed = 0.0;
        double pixels = 0.0;
        double processor = 0.002;
        double refresh = 1.0 / 60.0;
        double interval = kPaceInterval;
        float density = 1.0F;

        // The longest frame that the timer of the platforms tells.
        static constexpr double kTimer = 0.1;

        // Whether the frame thread waits inside the driver until the GPU drew the frame.
        bool blocks = false;

        // Every frame of this count takes a quarter of a second longer, as a hitch does.
        int hitch = 0;
        int late = 0;

        std::vector<std::string> draw(QualityController3D& quality, int frames, const QualityController3D::Uses& uses = {}) {
            std::vector<std::string> changes;
            for (int frame = 1; frame <= frames; ++frame) {
                const double scale = static_cast<double>(quality.getAdaptation().resolutionScale);
                const double gpu = fixed + pixels * scale * scale;
                const double work = blocks ? processor + gpu : processor;
                const bool hitches = hitch > 0 && frame % hitch == 0;
                const double shown = (std::ceil(std::max(work, gpu) / refresh - 1e-9) * refresh) + (hitches ? 0.25 : 0.0);
                late += shown > interval * 1.1 ? 1 : 0;

                const std::string before = Gpu::describe(quality);
                quality.addPace({.interval = interval, .passed = std::min(shown, kTimer), .work = work, .density = density}, uses);
                if (const std::string after = Gpu::describe(quality); after != before) {
                    changes.push_back(after);
                }
            }

            return changes;
        }
    };

    static constexpr double kPaceInterval = 1.0 / 60.0;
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
        controller.addFrame({.seconds = frame % 3 == 0 ? 0.010 : 0.060, .frame = frame}, kInterval, kInterval, {});
    }
    EXPECT_EQ(controller.getAdaptation().step, Step::None);

    // A spike that stays the last time of the GPU for several frames of the app is one slow frame.
    for (int repeated = 0; repeated < 10; ++repeated) {
        controller.addFrame({.seconds = 0.060, .frame = 61}, kInterval, 2.0 * kInterval, {});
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

// The clock of the GPU falls as the views shrink, so the time of a frame stays near the interval, and the frames that come late alone tell the size that fits. A size that did not fit waits long and longer for its next try, so the picture never swings, and another scene starts over.
TEST_F(QualityController3DTest, DrawsTheLargestViewsInTimeOnAGpuThatLowersItsClock) {
    controller.start(Quality3D::Adaptive{});
    Gpu gpu{.fixed = 0.004, .pixels = 0.022, .lowersClock = true};
    gpu.draw(controller, 600, {});
    EXPECT_EQ(Gpu::describe(controller), "resolution 85");

    // Ten minutes hold seven tries of the size that does not fit at the most, each of which goes back to the size before it.
    const std::vector<std::string> changes = gpu.draw(controller, 36000, {});
    EXPECT_LE(changes.size(), 14U);
    for (std::size_t index = 0; index < changes.size(); ++index) {
        EXPECT_EQ(changes[index], index % 2 == 0 ? "resolution 90" : "resolution 85") << index;
    }
    EXPECT_EQ(Gpu::describe(controller), "resolution 85");

    gpu.pixels = 0.010;
    constexpr int kLighterWorld = 0;
    gpu.draw(controller, 300, {.world = &kLighterWorld});
    EXPECT_EQ(Gpu::describe(controller), "none 100");
}

// A size that only just fits passes its first frames and fails later. It stays away longer after each failure, while the size below it holds, so the picture stands still for minutes.
TEST_F(QualityController3DTest, HoldsTheSizeBelowOneThatOnlyJustFits) {
    controller.start(Quality3D::Adaptive{});
    Gpu gpu{.fixed = 0.0043, .pixels = 0.0242, .lowersClock = true, .sway = 0.12};
    gpu.draw(controller, 600, {});

    int frames = 0;
    std::size_t changes = 0;
    for (int part = 0; part < 360; ++part) {
        changes += gpu.draw(controller, 100, {}).size();
        frames += Gpu::describe(controller) == "resolution 75" ? 100 : 0;
    }
    EXPECT_LE(changes, 14U);
    EXPECT_GT(frames, 30000);
}

// Frames that wait for the processor come late whatever the views draw, while the GPU works at a low clock for much of them, so the views keep their pixels.
TEST_F(QualityController3DTest, KeepsTheQualityWhereTheProcessorHoldsTheFramesBack) {
    controller.start(Quality3D::Adaptive{});
    for (std::uint64_t frame = 1; frame <= 600; ++frame) {
        controller.addFrame({.seconds = kInterval * 1.3, .frame = frame}, kInterval, kInterval * 2.0, {});
    }
    EXPECT_EQ(controller.getAdaptation().step, Step::None);

    // Single frames that the processor holds back come late while the clock of the GPU goes up and down.
    for (std::uint64_t frame = 601; frame <= 6000; ++frame) {
        const double seconds = kInterval * (frame % 50 < 8 ? 1.15 : 0.88);
        controller.addFrame({.seconds = seconds, .frame = frame}, kInterval, frame % 40 == 0 ? kInterval * 2.0 : kInterval, {});
    }
    EXPECT_EQ(controller.getAdaptation().step, Step::None);
}

// A device that heats up after minutes slows its GPU. The views shrink as the device tells it, before a frame comes late, never climb past the size that suits the heat and grow again once the device cooled.
TEST_F(QualityController3DTest, ShrinksTheViewsOfADeviceThatHeatsUpBeforeAFrameComesLate) {
    controller.start(Quality3D::Adaptive{});
    Gpu gpu{.fixed = 0.004, .pixels = 0.022, .lowersClock = true};
    gpu.draw(controller, 36000, {});
    ASSERT_EQ(Gpu::describe(controller), "resolution 85");

    gpu.fixed *= 1.2;
    gpu.pixels *= 1.2;
    gpu.late = 0;
    controller.setHeat(platform::ThermalState::Serious, false);
    gpu.draw(controller, 3000, {});
    EXPECT_EQ(gpu.late, 0);
    EXPECT_EQ(Gpu::describe(controller), "resolution 75");
    EXPECT_EQ(controller.getAdaptation().reason, Reason::Thermal);

    gpu.fixed /= 1.2;
    gpu.pixels /= 1.2;
    controller.setHeat(platform::ThermalState::Fair, false);
    gpu.draw(controller, 300, {});
    EXPECT_EQ(Gpu::describe(controller), "resolution 85");
}

// A frame is late against the pace that the app asks for, not against the refresh of the display, on a GPU that needs 14 milliseconds for the whole picture.
TEST_F(QualityController3DTest, TakesFramesForLateAgainstThePaceOfTheApp) {
    struct Case {
        double interval;
        double refresh;
        bool shrinks;
    };

    const std::vector<Case> cases{{1.0 / 60.0, 1.0 / 60.0, false}, {1.0 / 60.0, 1.0 / 120.0, false}, {1.0 / 30.0, 1.0 / 60.0, false}, {1.0 / 120.0, 1.0 / 120.0, true}};
    for (const Case& given : cases) {
        QualityController3D fresh;
        fresh.start(Quality3D::Adaptive{});
        Gpu gpu{.fixed = 0.002, .pixels = 0.012, .lowersClock = true, .interval = given.interval, .refresh = given.refresh};
        gpu.draw(fresh, 2000, {});
        EXPECT_EQ(fresh.getAdaptation().resolutionScale < 1.0F, given.shrinks) << given.interval << " " << given.refresh;
    }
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
            fresh.addFrame({.seconds = given.seconds, .frame = frame}, kInterval, kInterval, {});
        }
        EXPECT_EQ(fresh.getAdaptation().reason, given.reason) << given.seconds;
    }
}

// Nothing tells how fast the GPU of a phone in a browser is, so its views start by the density of the screen, whose pixels a fast GPU gets back within seconds, while a quality that the app sets starts whole.
TEST_F(QualityController3DTest, StartsByTheDensityOfTheScreenAndGrowsWithThePace) {
    struct Case {
        float density;
        float scale;
    };

    for (const Case& given : {Case{1.0F, 1.0F}, Case{2.0F, 0.75F}, Case{2.625F, 0.55F}, Case{3.0F, 0.5F}, Case{4.0F, 0.5F}}) {
        QualityController3D fresh;
        fresh.start(Quality3D::Adaptive{}, QualityController3D::Start::Density);
        Unmeasured phone{.pixels = 0.010, .density = given.density};
        phone.draw(fresh, 1);
        EXPECT_FLOAT_EQ(fresh.getAdaptation().resolutionScale, given.scale) << given.density;
        EXPECT_EQ(fresh.getAdaptation().reason, given.scale < 1.0F ? Reason::Pace : Reason::None) << given.density;

        phone.draw(fresh, 1200);
        EXPECT_EQ(Gpu::describe(fresh), "none 100") << given.density;
        EXPECT_EQ(phone.late, 0);
    }

    controller.start(Quality3D::Adaptive{}, QualityController3D::Start::Density);
    Unmeasured phone{.pixels = 0.010, .density = 3.0F};
    phone.draw(controller, 60);
    ASSERT_LT(controller.getAdaptation().resolutionScale, 1.0F);
    controller.start(Quality3D::Adaptive{});
    EXPECT_EQ(Gpu::describe(controller), "none 100");
}

// The views of a slow GPU shrink until their frames come in time, a GPU that is several times too slow within a second or two, and then hold still but for a try of the next size now and then, which gives way at once.
TEST_F(QualityController3DTest, ShrinksTheViewsOfASlowGpuByThePaceAlone) {
    struct Case {
        double pixels;
        int frames;
        bool blocks;
        float scale;
    };

    for (const Case& given : {Case{0.022, 240, false, 0.8F}, Case{0.050, 300, false, 0.5F}, Case{0.022, 600, true, 0.7F}}) {
        QualityController3D fresh;
        fresh.start(Quality3D::Adaptive{});
        Unmeasured phone{.fixed = 0.002, .pixels = given.pixels, .blocks = given.blocks};
        phone.draw(fresh, given.frames);
        phone.late = 0;
        phone.draw(fresh, 60);
        EXPECT_EQ(phone.late, 0) << given.pixels << given.blocks;
        EXPECT_EQ(fresh.getAdaptation().reason, Reason::Pace);

        // Ten minutes show less than one late frame in a hundred and a handful of tries.
        EXPECT_LE(phone.draw(fresh, 36000).size(), 16U) << given.pixels << given.blocks;
        EXPECT_LT(phone.late, 360) << given.pixels << given.blocks;
        EXPECT_GE(fresh.getAdaptation().resolutionScale, given.scale) << given.pixels << given.blocks;

        phone.pixels = 0.010;
        phone.draw(fresh, 18000);
        EXPECT_EQ(Gpu::describe(fresh), "none 100") << given.pixels << given.blocks;
    }
}

// The timer tells frames past a tenth of a second alike, so a GPU that is many times too slow keeps its smallest views, although they bring no pace that the controller could tell from the one before.
TEST_F(QualityController3DTest, KeepsTheSmallestViewsWhereEveryFrameIsLongerThanTheTimerTells) {
    QualityController3D fresh;
    fresh.start(Quality3D::Adaptive{});
    Unmeasured phone{.fixed = 0.078, .pixels = 0.42};
    ASSERT_FALSE(phone.draw(fresh, 120, {.sunShadows = true}).empty());
    EXPECT_FLOAT_EQ(fresh.getAdaptation().resolutionScale, 0.5F);
    EXPECT_TRUE(phone.draw(fresh, 3000, {.sunShadows = true}).empty());
}

// Late frames that no smaller view brings back come from something else, such as a slow processor or a browser that saves power, so the picture returns to its whole size and stays there.
TEST_F(QualityController3DTest, GivesThePictureBackWhereSmallerViewsBringNoBetterPace) {
    for (const double processor : {0.004, 0.028}) {
        QualityController3D fresh;
        fresh.start(Quality3D::Adaptive{});
        Unmeasured phone{.fixed = 0.030, .processor = processor};
        const std::vector<std::string> changes = phone.draw(fresh, 900);
        ASSERT_FALSE(changes.empty()) << processor;
        EXPECT_EQ(changes.back(), "none 100") << processor;
        EXPECT_TRUE(phone.draw(fresh, 36000).empty()) << processor;

        // A pace that gets better again is the one to hold, so a GPU that turns out too slow for it still shrinks the views.
        phone.fixed = 0.002;
        phone.processor = 0.004;
        phone.draw(fresh, 120);
        phone.pixels = 0.022;
        phone.draw(fresh, 600);
        EXPECT_LT(fresh.getAdaptation().resolutionScale, 1.0F) << processor;
    }
}

TEST_F(QualityController3DTest, KeepsTheQualityThroughHitchesAndAfterAPageComesBack) {
    controller.start(Quality3D::Adaptive{});
    Unmeasured phone{.pixels = 0.010, .hitch = 40};
    EXPECT_TRUE(phone.draw(controller, 6000).empty());

    // A processor that loads for two seconds holds the frames back without a word about the GPU.
    Unmeasured loading{.pixels = 0.010, .processor = 0.090};
    EXPECT_TRUE(loading.draw(controller, 20).empty());

    // A page in the background plays no frame, and the first one after it takes no time.
    controller.addPace({.interval = kPaceInterval, .passed = 0.0, .work = 0.002}, {});
    EXPECT_TRUE(phone.draw(controller, 6000).empty());

    // A display of 120 refreshes shows frames of 60 in a second in time.
    Unmeasured fast{.fixed = 0.012, .refresh = 1.0 / 120.0};
    EXPECT_TRUE(fast.draw(controller, 6000).empty());
}

// Frames that come as rarely as the app or the display asks for are in time, and a browser that shows 30 frames in a second whatever the app draws costs the picture its size for a moment once, not in every new world.
TEST_F(QualityController3DTest, TakesARarePaceThatIsWantedForNoSignOfASlowGpu) {
    for (const double refresh : {1.0 / 30.0, 1.0 / 60.0}) {
        QualityController3D fresh;
        fresh.start(Quality3D::Adaptive{});
        Unmeasured capped{.fixed = 0.030, .refresh = refresh, .interval = 1.0 / 30.0};
        EXPECT_TRUE(capped.draw(fresh, 6000).empty()) << refresh;
    }

    controller.start(Quality3D::Adaptive{});
    Unmeasured throttled{.fixed = 0.002, .pixels = 0.004, .refresh = 1.0 / 30.0};
    throttled.draw(controller, 900);
    ASSERT_EQ(Gpu::describe(controller), "none 100");
    constexpr std::array<int, 2> kWorlds{};
    for (const int& world : kWorlds) {
        EXPECT_TRUE(throttled.draw(controller, 6000, {.world = &world}).empty());
    }
}

// A phone that is a little too slow for its whole screen grows once, step by step, and then holds still for long, so nobody sees the picture change over and over.
TEST_F(QualityController3DTest, GrowsOnceAndRestsLongWhereTheWholeSizeDoesNotFit) {
    controller.start(Quality3D::Adaptive{}, QualityController3D::Start::Density);
    Unmeasured phone{.fixed = 0.002, .pixels = 0.022, .density = 3.0F};
    phone.draw(controller, 1);
    float last = controller.getAdaptation().resolutionScale;
    int falls = 0;
    for (int part = 0; part < 1200; ++part) {
        phone.draw(controller, 1);
        const float scale = controller.getAdaptation().resolutionScale;
        falls += scale < last ? 1 : 0;
        last = scale;
    }

    EXPECT_LE(falls, 1);
    EXPECT_GE(last, 0.8F);
    EXPECT_LE(phone.draw(controller, 36000).size(), 16U);
}

TEST_F(QualityController3DTest, ShrinksTheViewsOfAHotDeviceWithoutTheTimeOfTheGpu) {
    controller.start(Quality3D::Adaptive{});
    Unmeasured phone{.pixels = 0.010};
    controller.setHeat(platform::ThermalState::Serious, false);
    phone.draw(controller, 1200);
    EXPECT_EQ(Gpu::describe(controller), "resolution 85");
    EXPECT_EQ(controller.getAdaptation().reason, Reason::Thermal);

    controller.setHeat(platform::ThermalState::Nominal, false);
    phone.draw(controller, 600);
    EXPECT_EQ(Gpu::describe(controller), "none 100");
}

} // namespace haylen::graphics3d
