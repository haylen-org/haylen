#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/animation/Clip2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"

namespace haylen::animation2d {

class Skeleton2DTest : public ::testing::Test {
  protected:
    // Returns the message of the error that reading the document raises, or nothing when it reads.
    [[nodiscard]] static std::string readError(test::EngineFixture& fixture, const char* document) {
        try {
            static_cast<void>(test::SkeletonFiles::load(fixture.engine().getGraphics(), document));
        } catch (const std::invalid_argument& failure) {
            return failure.what();
        }

        return {};
    }
};

TEST_F(Skeleton2DTest, ReadsClipsWithTheirEventsAndData) {
    test::EngineFixture fixture;
    const std::shared_ptr<Skeleton2D> skeleton = test::SkeletonFiles::load(fixture.engine().getGraphics());
    ASSERT_EQ(skeleton->getClips().size(), 3U);
    const Clip2D* wave = skeleton->findClip("wave");
    ASSERT_NE(wave, nullptr);
    EXPECT_FLOAT_EQ(wave->duration, 1.0F);
    ASSERT_EQ(wave->events.size(), 1U);
    EXPECT_EQ(wave->events[0].name, "step");
    EXPECT_FLOAT_EQ(wave->events[0].time, 0.5F);
    EXPECT_EQ(wave->events[0].data, (core::Json{{"foot", "left"}, {"weight", 2}}));
    EXPECT_EQ(skeleton->getEvents(), (std::vector<std::string>{"step"}));
    EXPECT_EQ(skeleton->findClip("swim"), nullptr);
}

TEST_F(Skeleton2DTest, ExplainsBadFiles) {
    test::EngineFixture fixture;
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}, {"name": "arm", "parent": "torso"}]})"), "The bone \"arm\" of \"hero.skeleton2d\" names the unknown bone \"torso\".");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "slots": [{"name": "a", "bone": "root", "attachment": "x"}]})"), "The slot \"a\" of \"hero.skeleton2d\" starts with the attachment \"x\", which no skin has.");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "clips": {"walk": {"bones": {"root": {"spin": []}}}}})"), "The key \"clips.walk.bones.root\" of \"hero.skeleton2d\" has the unknown key \"spin\". It takes \"rotate\", \"translate\" or \"scale\".");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "clips": {"walk": {"bones": {"root": {"rotate": [{"time": 1}, {"time": 0}]}}}}})"), "The keys of the rotate of the bone \"root\" in the clip \"walk\" of \"hero.skeleton2d\" must follow each other in time.");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "slots": [{"name": "a", "bone": "root"}], "skins": {"default": {"a": {"x": {"frame": "missing"}}}}})"), "The frame \"missing\" of the attachment \"x\" of the slot \"a\" of \"hero.skeleton2d\" does not exist in the atlas of the skeleton.");

    const std::string mesh = R"({"bones": [{"name": "root"}], "slots": [{"name": "cape", "bone": "root"}], "skins": {"default": {"cape": {"cape": {"type": "mesh", "vertices": [0, 0, 10, 0, 10, 10], "uvs": [0, 0, 1, 0, 1, 1], "triangles": )";
    EXPECT_EQ(readError(fixture, (mesh + "[-1, 1, 2]}}}}}").c_str()), "The key \"skins.default.cape.cape.triangles[0]\" of \"hero.skeleton2d\" needs a whole number from 0 to 4294967295, not -1.");
    EXPECT_EQ(readError(fixture, (mesh + "[0, 1, 2.5]}}}}}").c_str()), "The key \"skins.default.cape.cape.triangles[2]\" of \"hero.skeleton2d\" needs a whole number, not 2.5.");
    EXPECT_EQ(readError(fixture, (mesh + "[0, 1, 4294967296]}}}}}").c_str()), "The key \"skins.default.cape.cape.triangles[2]\" of \"hero.skeleton2d\" needs a whole number from 0 to 4294967295, not 4294967296.");
    EXPECT_EQ(readError(fixture, (mesh + "[0, 1, 3]}}}}}").c_str()), "A triangle of the attachment \"cape\" of the slot \"cape\" of \"hero.skeleton2d\" refers to a vertex that does not exist.");

    const std::string wave = R"(, "clips": {"wave": {"deform": {"cape": {"cape": [{"offsets": [0, 0, 0, 0, 0, 0]}]}}}}})";
    EXPECT_EQ(readError(fixture, (mesh + "[0, 1, 2]}}}, \"summer\": {\"cape\": {\"cape\": {\"type\": \"mesh\", \"vertices\": [0, 0, 10, 0, 10, 10, 0, 10], \"uvs\": [0, 0, 1, 0, 1, 1, 0, 1], \"triangles\": [0, 1, 2]}}}}" + wave).c_str()), "The deform in the clip \"wave\" of \"hero.skeleton2d\" names \"cape\" of the slot \"cape\", whose meshes in the skins of the skeleton have different numbers of vertices. Give the mesh the same vertices in every skin, or another name in one of them.");

    EXPECT_EQ(readError(fixture, R"({"bones": []})"), "The skeleton \"hero.skeleton2d\" needs at least one bone.");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "bonus": 1})"), "The file \"hero.skeleton2d\" has the unknown key \"bonus\". It takes \"atlas\", \"bones\", \"slots\", \"skins\", \"ik\", \"transform\" or \"clips\".");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root", "roation": 90}]})"), "The key \"bones[0]\" of \"hero.skeleton2d\" has the unknown key \"roation\". It takes \"name\", \"parent\", \"x\", \"y\", \"rotation\", \"scaleX\", \"scaleY\" or \"length\".");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "clips": {"walk": {"bones": {"root": {"rotate": [{"angle": 90}]}}}}})"), "The key \"clips.walk.bones.root.rotate[0]\" of \"hero.skeleton2d\" has the unknown key \"angle\". It takes \"time\", \"curve\" or \"value\".");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "slots": [{"name": "a", "bone": "root"}, {"name": "b", "bone": "root"}], "clips": {"swap": {"drawOrder": [{"order": ["a", "a"]}]}}})"), "Every draw order key in the clip \"swap\" of \"hero.skeleton2d\" lists every slot once.");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "slots": [{"name": "a", "bone": "root"}], "clips": {"swap": {"drawOrder": [{"time": 1, "order": ["a"]}, {"time": 0, "order": ["a"]}]}}})"), "The draw order keys in the clip \"swap\" of \"hero.skeleton2d\" must follow each other in time.");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "slots": [{"name": "glow", "bone": "root", "blend": "softLight"}]})"), "The slot \"glow\" of \"hero.skeleton2d\" has the blend mode \"softLight\", which mixes with what lies below and blends groups alone.");
    EXPECT_EQ(readError(fixture, R"({"bones": [{"name": "root"}], "clips": {"walk": {"bones": {"root": {"rotate": [{"curve": "wobbly"}]}}}}})"), "The key \"clips.walk.bones.root.rotate[0].curve\" of \"hero.skeleton2d\" needs \"linear\", \"step\", the name of an easing or four numbers of a Bezier curve, not \"wobbly\".");

    try {
        static_cast<void>(Skeleton2D::atlasPath(core::Json::parse(R"({"bones": []})"), "hero.skeleton2d"));
        ADD_FAILURE() << "A skeleton file without an atlas was read.";
    } catch (const std::invalid_argument& failure) {
        EXPECT_STREQ(failure.what(), "The file \"hero.skeleton2d\" lacks the key \"atlas\".");
    }
}

} // namespace haylen::animation2d
