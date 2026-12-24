#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::animation3d {

// Builds clips from tracks, events and glTF files, samples them in one buffer and edits them.
class Clip3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static gltf::GltfDocument3D read(std::string_view path) {
        static const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        return gltf::GltfReader3D::read(*files, path);
    }

    [[nodiscard]] static Track3D line(std::string target, std::string property, std::vector<float> times, std::vector<float> values) {
        return Track3D({.target = std::move(target), .property = std::move(property), .times = std::move(times), .values = std::move(values)});
    }

    [[nodiscard]] static Clip3D walk() {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hips", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 1.0F, 0.0F, 2.0F, 1.0F, 0.0F}}));
        tracks.push_back(line("Lamp", "light.intensity", {0.0F, 0.5F, 1.0F}, {1.0F, 3.0F, 1.0F}));
        tracks.push_back(Track3D({.target = "Hips", .property = "mood", .type = Track3D::Type::String, .interpolation = animation::Interpolation::Step, .times = {0.0F, 0.5F}, .strings = {"calm", "happy"}}));
        return Clip3D({.name = "walk", .tracks = std::move(tracks), .events = {{.time = 0.75F, .name = "step", .data = {{"foot", "right"}}}, {.time = 0.25F, .name = "step", .data = {{"foot", "left"}}}}});
    }

    // The problem of the read error that the clip of the first animation of a document throws, or nothing for a document that makes a clip.
    [[nodiscard]] static std::optional<gltf::GltfReadError3D::Problem> problemOf(const gltf::GltfDocument3D& document) {
        try {
            static_cast<void>(Clip3D::fromGltf(document, 0));
        } catch (const gltf::GltfReadError3D& error) {
            return error.getProblem();
        }

        return std::nullopt;
    }

    [[nodiscard]] static std::vector<float> sample(const Clip3D& clip, float time) {
        std::vector<float> values(clip.getValueCount());
        std::vector<std::size_t> cursors(clip.getTracks().size());
        clip.sample(time, values, cursors);
        return values;
    }

    // The values of the walk without its string track, whose keys count differently once edits add keys.
    [[nodiscard]] static std::vector<float> numbers(const Clip3D& clip, float time) {
        std::vector<float> values = sample(clip, time);
        values.resize(4);
        return values;
    }
};

// A clip lays the values of its tracks one after another, keeps its events in the order of their times and lasts until its last key or event.
TEST_F(Clip3DTest, SamplesEveryTrackIntoOneBuffer) {
    const Clip3D clip = walk();
    EXPECT_EQ(clip.getDuration(), 1.0F);
    EXPECT_EQ(clip.getValueCount(), 5U);
    EXPECT_EQ(clip.getValueOffset(1), 3U);
    EXPECT_EQ(clip.findTrack("Lamp", "light.intensity"), 1U);
    EXPECT_FALSE(clip.findTrack("Lamp", "position").has_value());
    EXPECT_EQ(clip.getEvents()[0].data.at("foot"), "left");
    EXPECT_EQ(sample(clip, 0.5F), (std::vector<float>{1.0F, 1.0F, 0.0F, 3.0F, 1.0F}));
    EXPECT_THROW(static_cast<void>(clip.getValueOffset(3)), std::out_of_range);

    std::vector<float> values(clip.getValueCount());
    std::vector<std::size_t> cursors(clip.getTracks().size());
    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 120; ++frame) {
        clip.sample(static_cast<float>(frame) / 120.0F, values, cursors);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(Clip3DTest, RefusesTracksAndEventsThatBreakTheRules) {
    std::vector<Track3D> twice;
    twice.push_back(line("Lamp", "light.intensity", {0.0F}, {1.0F}));
    twice.push_back(line("Lamp", "light.intensity", {0.0F}, {2.0F}));
    EXPECT_THROW(Clip3D({.name = "glow", .tracks = twice}), std::invalid_argument);
    try {
        const Clip3D clip({.name = "glow", .tracks = std::move(twice)});
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The clip \"glow\" holds the \"light.intensity\" track of \"Lamp\" twice, while a clip animates each property of a target once.");
    }

    EXPECT_THROW(Clip3D({.name = "glow", .events = {{.time = -1.0F, .name = "flash"}}}), std::invalid_argument);
    EXPECT_THROW(Clip3D({.name = "glow", .events = {{.time = 1.0F}}}), std::invalid_argument);
    EXPECT_THROW(Clip3D({.name = "glow", .events = {{.time = 2.0F, .name = "flash"}}, .duration = 1.0F}), std::invalid_argument);
}

// The clip of a glTF animation names its nodes by their names and moves their transforms with the interpolation of each sampler.
TEST_F(Clip3DTest, ReadsTheAnimationsOfAGltfFile) {
    const gltf::GltfDocument3D document = read("character.glb");
    const Clip3D clip = Clip3D::fromGltf(document, 0);
    EXPECT_EQ(clip.getName(), "Wave");
    EXPECT_EQ(clip.getDuration(), 1.0F);
    ASSERT_EQ(clip.getTracks().size(), 3U);
    const Track3D& rotation = clip.getTracks()[0];
    EXPECT_EQ(rotation.getTarget(), "Spine");
    EXPECT_EQ(rotation.getProperty(), "rotation");
    EXPECT_EQ(rotation.getType(), Track3D::Type::Quat);
    EXPECT_EQ(clip.getTracks()[1].getProperty(), "position");
    EXPECT_EQ(clip.getTracks()[1].getInterpolation(), animation::Interpolation::Step);
    EXPECT_EQ(clip.getTracks()[2].getProperty(), "scale");
    EXPECT_EQ(clip.getTracks()[2].getInterpolation(), animation::Interpolation::CubicSpline);

    const std::vector<float> values = sample(clip, 0.25F);
    EXPECT_TRUE(math::Quat::approximately({values[0], values[1], values[2], values[3]}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.7853982F)));
    EXPECT_EQ(values[5], 1.0F);
    EXPECT_EQ(sample(clip, 0.5F)[5], 1.25F);
    EXPECT_FLOAT_EQ(sample(clip, 0.5F)[7], 1.5F);

    const Clip3D morph = Clip3D::fromGltf(read("morph.glb"), 0);
    ASSERT_EQ(morph.getTracks().size(), 1U);
    EXPECT_EQ(morph.getTracks()[0].getTarget(), "Quad");
    EXPECT_EQ(morph.getTracks()[0].getComponentCount(), 2U);
    // The file keeps the weights in bytes, so the track keeps them in steps, while the floats of the other file stay floats.
    EXPECT_EQ(morph.getTracks()[0].getStorage(), Track3D::Storage::Quantized);
    EXPECT_EQ(rotation.getStorage(), Track3D::Storage::Float);
    EXPECT_EQ(sample(morph, 0.0F), (std::vector<float>{0.0F, 1.0F}));
    EXPECT_THROW(static_cast<void>(Clip3D::fromGltf(document, 1)), std::out_of_range);
}

// The pointers of `KHR_animation_pointer` key the property of the node, the camera, the light or the material that they name, a camera and a light on every node that holds them and a material as one track named after its pointer, while a pointer that no clip keys stays out of the clip.
TEST_F(Clip3DTest, ReadsThePointersOfAGltfAnimation) {
    const gltf::GltfDocument3D document = read("animation-pointer.glb");
    const Clip3D clip = Clip3D::fromGltf(document, 0);
    ASSERT_EQ(clip.getTracks().size(), 7U);
    EXPECT_EQ(clip.getTracks()[0].getTarget(), "Sign");
    EXPECT_EQ(clip.getTracks()[0].getProperty(), "position");
    EXPECT_EQ(clip.getTracks()[1].getProperty(), "visible");
    EXPECT_EQ(clip.getTracks()[1].getType(), Track3D::Type::Boolean);
    EXPECT_EQ(clip.getTracks()[2].getTarget(), "Lamp");
    EXPECT_EQ(clip.getTracks()[2].getProperty(), "light3d.intensity");
    EXPECT_EQ(clip.getTracks()[3].getTarget(), "Lens");
    EXPECT_EQ(clip.getTracks()[3].getProperty(), "camera3d.fieldOfView");
    EXPECT_EQ(clip.getTracks()[4].getTarget(), "/materials/0/pbrMetallicRoughness/baseColorFactor");
    EXPECT_EQ(clip.getTracks()[4].getProperty(), Clip3D::kMaterialTrack);
    EXPECT_EQ(clip.getTracks()[4].getType(), Track3D::Type::Vec4);
    EXPECT_EQ(clip.getTracks()[5].getType(), Track3D::Type::Vec2);
    EXPECT_EQ(clip.getTracks()[6].getTarget(), "Badge");
    EXPECT_EQ(clip.getTracks()[6].getProperty(), "selectable");
    EXPECT_EQ(clip.getTracks()[6].getType(), Track3D::Type::Boolean);

    const std::vector<float> values = sample(clip, 0.5F);
    EXPECT_FLOAT_EQ(values[1], 1.0F);
    EXPECT_EQ(values[3], 1.0F);
    EXPECT_EQ(sample(clip, 1.0F)[3], 0.0F);
    EXPECT_FLOAT_EQ(values[4], 20.0F);
    EXPECT_FLOAT_EQ(values[5], 1.0F);
    EXPECT_FLOAT_EQ(values[6], 0.5F);
    EXPECT_FLOAT_EQ(values[8], 0.5F);
    EXPECT_FLOAT_EQ(values[10], 0.25F);
    EXPECT_TRUE(Clip3D::keysGltfChannel(document, 0, 5));
    EXPECT_TRUE(Clip3D::keysGltfChannel(document, 0, 6));
    EXPECT_FALSE(Clip3D::keysGltfChannel(document, 0, 7));
}

// A document made in code is checked again, so a hostile channel is refused as a read error of the file, with a sentence that names the file and the animation.
TEST_F(Clip3DTest, RefusesHostileGltfAnimations) {
    gltf::GltfDocument3D document = read("character.glb");
    document.animations[0].channels[0].sampler = 9;
    try {
        static_cast<void>(Clip3D::fromGltf(document, 0));
        ADD_FAILURE() << "The clip of a channel without its sampler was made.";
    } catch (const gltf::GltfReadError3D& error) {
        EXPECT_EQ(error.getProblem(), gltf::GltfReadError3D::Problem::InvalidIndex);
        EXPECT_STREQ(error.what(), "The animation 0 of the glTF file \"character.glb\" does not make a clip, since channel 0 names sampler 9, which the animation lacks. Export the model again from the tool that made it, so it follows glTF 2.0.");
    }

    gltf::GltfDocument3D weights = read("character.glb");
    weights.animations[0].channels[0].path = gltf::GltfAnimation3D::Path::Weights;
    EXPECT_EQ(problemOf(weights), gltf::GltfReadError3D::Problem::AnimationTarget);
    weights.nodes[3].mesh = 0;
    weights.meshes[0].primitives[0].targets.emplace_back();
    EXPECT_EQ(problemOf(weights), gltf::GltfReadError3D::Problem::AccessorFormat);

    gltf::GltfDocument3D unordered = read("character.glb");
    unordered.animations[0].samplers[0].input = unordered.animations[0].samplers[0].output;
    EXPECT_EQ(problemOf(unordered), gltf::GltfReadError3D::Problem::AccessorFormat);

    gltf::GltfDocument3D missing = read("character.glb");
    missing.animations[0].samplers[0].output = 99;
    EXPECT_EQ(problemOf(missing), gltf::GltfReadError3D::Problem::InvalidIndex);

    gltf::GltfDocument3D duplicated = read("character.glb");
    duplicated.nodes[5].name = "Spine";
    const Clip3D clip = Clip3D::fromGltf(duplicated, 0);
    EXPECT_EQ(clip.getTracks()[0].getTarget(), "/nodes/3");
    EXPECT_EQ(clip.getTracks()[1].getTarget(), "/nodes/5");
}

// A trim keeps the part between its ends with its events, a join plays one clip after the other, and a resample and an optimization keep the values within their tolerance.
TEST_F(Clip3DTest, EditsReturnNewClips) {
    const Clip3D clip = walk();
    const Clip3D part = clip.trimmed(0.5F, 1.0F);
    EXPECT_EQ(part.getDuration(), 0.5F);
    ASSERT_EQ(part.getEvents().size(), 1U);
    EXPECT_EQ(part.getEvents()[0].time, 0.25F);
    EXPECT_EQ(numbers(part, 0.0F), numbers(clip, 0.5F));
    EXPECT_THROW(static_cast<void>(clip.trimmed(0.5F, 2.0F)), std::invalid_argument);

    const Clip3D twice = clip.joined(clip.renamed("again"));
    EXPECT_EQ(twice.getName(), "walk");
    EXPECT_EQ(twice.getDuration(), 2.0F);
    EXPECT_EQ(twice.getEvents().size(), 4U);
    EXPECT_EQ(numbers(twice, 1.5F), numbers(clip, 0.5F));

    // A lamp that changes in the middle of its clip alone holds its values up to the join and after it.
    std::vector<Track3D> tracks;
    tracks.push_back(line("Lamp", "light.intensity", {0.25F, 0.5F}, {1.0F, 3.0F}));
    const Clip3D blink({.name = "blink", .tracks = std::move(tracks), .duration = 1.0F});
    const Clip3D blinks = blink.joined(blink);
    EXPECT_EQ(sample(blinks, 0.75F), std::vector<float>{3.0F});
    EXPECT_EQ(sample(blinks, 1.125F), std::vector<float>{1.0F});
    EXPECT_EQ(sample(blinks, 1.5F), std::vector<float>{3.0F});

    const Clip3D even = clip.resampled(10.0F);
    EXPECT_EQ(even.getTracks()[0].getKeyCount(), 11U);
    EXPECT_EQ(even.getTracks()[2].getKeyCount(), 2U);
    const Clip3D fewer = even.optimized(0.001F);
    EXPECT_EQ(fewer.getTracks()[0].getKeyCount(), 2U);
    EXPECT_EQ(fewer.getTracks()[1].getKeyCount(), 3U);

    const Clip3D small = even.compressed(0.01F);
    EXPECT_LT(small.getMemorySize(), even.getMemorySize());
    for (int step = 0; step <= 20; ++step) {
        const float time = static_cast<float>(step) / 20.0F;
        const std::vector<float> exact = sample(even, time);
        const std::vector<float> approximate = sample(small, time);
        for (std::size_t index = 0; index < exact.size(); ++index) {
            EXPECT_NEAR(approximate[index], exact[index], 0.01F) << time;
        }
    }
}

// An additive clip holds the difference to a reference pose, and a sequence of morph targets plays each target fully at its frame.
TEST_F(Clip3DTest, MakesAdditiveClipsAndMorphSequences) {
    const Clip3D clip = walk();
    const Clip3D additive = clip.toAdditive(clip, 0.0F);
    EXPECT_EQ(sample(additive, 0.0F), (std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.0F}));
    EXPECT_EQ(sample(additive, 0.5F), (std::vector<float>{1.0F, 0.0F, 0.0F, 2.0F, 1.0F}));
    EXPECT_THROW(static_cast<void>(clip.toAdditive(Clip3D({.name = "empty"}), 0.0F)), std::invalid_argument);

    const Clip3D sequence = Clip3D::fromMorphSequence({.name = "talk", .target = "Face", .targetCount = 3, .framesPerSecond = 2.0F});
    EXPECT_EQ(sequence.getDuration(), 1.5F);
    EXPECT_EQ(sample(sequence, 0.5F), (std::vector<float>{0.0F, 1.0F, 0.0F}));
    EXPECT_EQ(sample(sequence, 1.25F), (std::vector<float>{0.5F, 0.0F, 0.5F}));
    EXPECT_EQ(sample(sequence, 1.5F), (std::vector<float>{1.0F, 0.0F, 0.0F}));
    EXPECT_THROW(static_cast<void>(Clip3D::fromMorphSequence({.name = "talk", .target = "Face", .targetCount = 0})), std::invalid_argument);
}

} // namespace haylen::animation3d
