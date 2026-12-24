#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Quat.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tools::model {

// Prepares the animation of a walker, whose hips under a root that stays walk four meters along `z` and rise by a fifth of a meter in two seconds, while its spine turns.
class ClipPreparerTest : public ::testing::Test {
  protected:
    ClipPreparerTest() {
        app.write("haylen.json", R"({"name": "Clip Test", "identifier": "com.haylen.app.prepare"})");
        writeWalker();
    }

    void writeWalker(const core::Json& behaviors = nullptr) const {
        const std::vector<float> times{0.0F, 1.0F, 2.0F};
        const std::vector<float> walk{0.0F, 1.0F, 0.0F, 0.0F, 1.2F, 2.0F, 0.0F, 1.0F, 4.0F};
        const std::vector<float> turn{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.70710677F, 0.0F, 0.70710677F, 0.0F, 0.0F, 0.0F, 1.0F};
        test::GltfFiles::File file;
        const std::uint32_t timesAt = test::GltfFiles::append(file.binary, times);
        const std::uint32_t walkAt = test::GltfFiles::append(file.binary, walk);
        const std::uint32_t turnAt = test::GltfFiles::append(file.binary, turn);
        file.document = {
            {"asset", {{"version", "2.0"}}}, {"buffers", {{{"byteLength", file.binary.size()}}}}, {"bufferViews", {{{"buffer", 0}, {"byteOffset", timesAt}, {"byteLength", times.size() * 4}}, {{"buffer", 0}, {"byteOffset", walkAt}, {"byteLength", walk.size() * 4}}, {{"buffer", 0}, {"byteOffset", turnAt}, {"byteLength", turn.size() * 4}}}}, {"accessors", {{{"bufferView", 0}, {"componentType", 5126}, {"count", 3}, {"type", "SCALAR"}, {"min", {0.0}}, {"max", {2.0}}}, {{"bufferView", 1}, {"componentType", 5126}, {"count", 3}, {"type", "VEC3"}}, {{"bufferView", 2}, {"componentType", 5126}, {"count", 3}, {"type", "VEC4"}}}}, {"nodes", {{{"name", "Root"}, {"children", {1}}}, {{"name", "Hips"}, {"children", {2}}, {"translation", {0.0, 1.0, 0.0}}}, {{"name", "Spine"}}}}, {"skins", {{{"joints", {0, 1, 2}}}}}, {"animations", {{{"name", "Take"}, {"samplers", {{{"input", 0}, {"output", 1}}, {{"input", 0}, {"output", 2}}}}, {"channels", {{{"sampler", 0}, {"target", {{"node", 1}, {"path", "translation"}}}}, {{"sampler", 1}, {"target", {{"node", 2}, {"path", "rotation"}}}}}}}}},
        };
        if (!behaviors.is_null()) {
            file.document["extensionsUsed"] = {"KHR_interactivity"};
            file.document["extensions"]["KHR_interactivity"] = behaviors;
        }

        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/models/walker.glb", test::TestFiles::toText(glb));
    }

    int run(std::vector<std::string> arguments, const std::string& model = "models/walker.glb") {
        output.str("");
        errors.str("");
        arguments.insert(arguments.begin(), {"prepare", "--app", app.getPath().generic_string(), "--model", model});
        return ModelTool(output, errors).run(arguments);
    }

    [[nodiscard]] gltf::GltfDocument3D read(const std::string& model = "models/walker.glb") const {
        const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
        return gltf::GltfReader3D::read(*package, model);
    }

    static std::vector<float> readTimes(const gltf::GltfDocument3D& document, std::size_t animation, std::size_t channel) {
        const gltf::GltfAnimation3D& source = document.animations.at(animation);
        return gltf::AccessorReader3D::readFloats(document, source.samplers.at(source.channels.at(channel).sampler).input);
    }

    static std::vector<float> readValues(const gltf::GltfDocument3D& document, std::size_t animation, std::size_t channel) {
        const gltf::GltfAnimation3D& source = document.animations.at(animation);
        return gltf::AccessorReader3D::readFloats(document, source.samplers.at(source.channels.at(channel).sampler).output);
    }

    static std::vector<float> sample(const animation3d::Clip3D& clip, float time) {
        std::vector<float> values(clip.getValueCount());
        std::vector<std::size_t> cursors(clip.getTracks().size());
        clip.sample(time, values, cursors);
        return values;
    }

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

TEST_F(ClipPreparerTest, CutsTheOneAnimationIntoNamedClipsThatStartAtZero) {
    ASSERT_EQ(run({"--clips", "walk:0:1,turn: left:0.5:2"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    ASSERT_EQ(document.animations.size(), 2U);
    EXPECT_EQ(document.animations[0].name, "walk");
    EXPECT_EQ(document.animations[1].name, "turn: left");
    EXPECT_FLOAT_EQ(document.getDuration(0), 1.0F);
    EXPECT_FLOAT_EQ(document.getDuration(1), 1.5F);
    EXPECT_EQ(readTimes(document, 1, 0), (std::vector<float>{0.0F, 0.5F, 1.5F}));
    EXPECT_FLOAT_EQ(readValues(document, 1, 0)[2], 1.0F);
    EXPECT_NE(output.str().find("Wrote 2 animations.\n"), std::string::npos) << output.str();
}

TEST_F(ClipPreparerTest, PlaysTheClipsInPlaceAndKeepsTheirHeight) {
    ASSERT_EQ(run({"--in-place"}), 0) << errors.str();

    const std::vector<float> values = readValues(read(), 0, 0);
    const std::vector<float> expected{0.0F, 1.0F, 0.0F, 0.0F, 1.2F, 0.0F, 0.0F, 1.0F, 0.0F};
    ASSERT_EQ(values.size(), expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        EXPECT_NEAR(values[index], expected[index], 1e-6F) << index;
    }
}

TEST_F(ClipPreparerTest, KeepsTheTracksOfTheNamedTransformsAlone) {
    ASSERT_EQ(run({"--tracks", "rotation"}), 0) << errors.str();
    const gltf::GltfDocument3D document = read();
    ASSERT_EQ(document.animations.at(0).channels.size(), 1U);
    EXPECT_EQ(document.animations[0].channels[0].path, gltf::GltfAnimation3D::Path::Rotation);

    ASSERT_EQ(run({"--tracks", "scale"}), 0) << errors.str();
    EXPECT_TRUE(read().animations.empty());
}

TEST_F(ClipPreparerTest, ResamplesAtAFixedRateAndDropsTheKeysThatTheOthersBringBack) {
    ASSERT_EQ(run({"--sample-rate", "10"}), 0) << errors.str();
    EXPECT_EQ(readTimes(read(), 0, 0).size(), 21U);

    ASSERT_EQ(run({"--max-error", "0.001"}), 0) << errors.str();
    const gltf::GltfDocument3D document = read();
    EXPECT_EQ(readTimes(document, 0, 0).size(), 3U);
    EXPECT_FLOAT_EQ(document.getDuration(0), 2.0F);
}

// The rotations come back within the error from half the bytes, in the track of the app too, while the positions, which the format takes only as floats, and rotations that ask for less than a step moves stay floats.
TEST_F(ClipPreparerTest, KeepsRotationsInStepsOfSixteenBitsWithinTheError) {
    const animation3d::Clip3D before = animation3d::Clip3D::fromGltf(read(), 0);
    ASSERT_EQ(run({"--sample-rate", "30", "--max-error", "0.001", "--quantize-clips"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const gltf::GltfAnimation3D& animation = document.animations.at(0);
    const gltf::GltfAccessor3D& turns = document.accessors.at(animation.samplers.at(animation.channels.at(1).sampler).output);
    EXPECT_EQ(turns.componentType, gltf::GltfAccessor3D::ComponentType::Short);
    EXPECT_TRUE(turns.normalized);
    EXPECT_EQ(document.accessors.at(animation.samplers.at(animation.channels.at(0).sampler).output).componentType, gltf::GltfAccessor3D::ComponentType::Float);

    const animation3d::Clip3D after = animation3d::Clip3D::fromGltf(document, 0);
    EXPECT_EQ(after.getTracks()[0].getStorage(), animation3d::Track3D::Storage::Float);
    EXPECT_EQ(after.getTracks()[1].getStorage(), animation3d::Track3D::Storage::Quantized);
    for (int step = 0; step <= 60; ++step) {
        const float time = static_cast<float>(step) / 30.0F;
        const std::vector<float> exact = sample(before, time);
        const std::vector<float> prepared = sample(after, time);
        for (std::size_t index = 0; index < 3; ++index) {
            EXPECT_NEAR(prepared[index], exact[index], 0.001F) << time;
        }
        EXPECT_LE(math::Quat::angleBetween({prepared[3], prepared[4], prepared[5], prepared[6]}, {exact[3], exact[4], exact[5], exact[6]}), 0.0015F) << time;
    }

    writeWalker();
    ASSERT_EQ(run({"--max-error", "0.0001", "--quantize-clips"}), 0) << errors.str();
    EXPECT_EQ(animation3d::Clip3D::fromGltf(read(), 0).getTracks()[1].getStorage(), animation3d::Track3D::Storage::Float);
}

TEST_F(ClipPreparerTest, KeepsMorphWeightsInStepsAndTheOtherTracksAsTheyWere) {
    for (const char* file : {"morph.glb", "animation-pointer.glb", "character.glb"}) {
        app.write(std::string("content/models/") + file, test::TestFiles::readText(test::GltfFiles::getFolder() / "content" / file));
        const std::string model = std::string("models/") + file;
        const gltf::GltfDocument3D original = read(model);
        const animation3d::Clip3D before = animation3d::Clip3D::fromGltf(original, 0);
        ASSERT_EQ(run({"--quantize-clips"}, model), 0) << errors.str();

        const gltf::GltfDocument3D document = read(model);
        const animation3d::Clip3D after = animation3d::Clip3D::fromGltf(document, 0);
        ASSERT_EQ(after.getTracks().size(), before.getTracks().size()) << file;
        for (std::size_t track = 0; track < before.getTracks().size(); ++track) {
            const animation3d::Track3D& source = before.getTracks()[track];
            const bool steps = after.getTracks()[track].getStorage() == animation3d::Track3D::Storage::Quantized;
            const bool normalizes = source.getType() == animation3d::Track3D::Type::Quat || source.getType() == animation3d::Track3D::Type::Weights;
            EXPECT_EQ(steps, normalizes && source.getInterpolation() != animation::Interpolation::CubicSpline) << file << " " << source.describe();

            const std::vector<float> expected = source.getValues();
            const std::vector<float> values = after.getTracks()[track].getValues();
            ASSERT_EQ(values.size(), expected.size()) << file;
            for (std::size_t index = 0; index < expected.size(); ++index) {
                EXPECT_NEAR(values[index], expected[index], steps ? 1.1F / 32767.0F : 0.0F) << file << " " << source.describe();
            }
        }
    }
}

TEST_F(ClipPreparerTest, KeepsTheLengthOfAClipWhoseTracksRestBeforeItsEnd) {
    ASSERT_EQ(run({"--in-place", "--tracks", "translation", "--clips", "rest:0:1", "--max-error", "0.5"}), 0) << errors.str();
    EXPECT_FLOAT_EQ(read().getDuration(0), 1.0F);
}

TEST_F(ClipPreparerTest, KeepsThePropertiesThatPointersNameAndCubicSplines) {
    for (const char* file : {"animation-pointer.glb", "character.glb"}) {
        app.write(std::string("content/models/") + file, test::TestFiles::readText(test::GltfFiles::getFolder() / "content" / file));
        const std::string model = std::string("models/") + file;
        const gltf::GltfDocument3D before = read(model);
        ASSERT_EQ(run({"--clips", "half:0:0.5"}, model), 0) << errors.str();

        const gltf::GltfDocument3D document = read(model);
        ASSERT_EQ(document.animations.size(), 1U) << file;
        ASSERT_EQ(document.animations[0].channels.size(), before.animations[0].channels.size()) << file;
        EXPECT_FLOAT_EQ(document.getDuration(0), 0.5F) << file;
        for (std::size_t channel = 0; channel < before.animations[0].channels.size(); ++channel) {
            EXPECT_EQ(document.animations[0].channels[channel].pointer, before.animations[0].channels[channel].pointer) << file;
        }
    }
}

// A behavior graph starts an animation by its place, which another set of animations would give to another one.
TEST_F(ClipPreparerTest, KeepsThePlacesOfTheAnimationsThatBehaviorGraphsStart) {
    writeWalker({{"graphs", {core::Json::object()}}});
    EXPECT_EQ(run({"--clips", "walk:0:1"}), 1);
    EXPECT_NE(errors.str().find("start its animations by their places"), std::string::npos) << errors.str();
    EXPECT_EQ(run({"--tracks", "scale"}), 1);
    EXPECT_NE(errors.str().find("start its animations by their places"), std::string::npos) << errors.str();
    EXPECT_EQ(run({"--tracks", "rotation"}), 0) << errors.str();
}

TEST_F(ClipPreparerTest, RefusesClipsThatAreNoPartOfOneAnimation) {
    EXPECT_EQ(run({"--clips", "walk:1:2.5"}), 1);
    EXPECT_EQ(errors.str(), "Error: The clip \"walk\" runs from 1 to 2.5 seconds, which is no part of the animation of the glTF file \"models/walker.glb\", whose length is 2 seconds.\n");
    EXPECT_EQ(run({"--clips", "walk:1"}), 1);
    EXPECT_EQ(errors.str(), "Error: The option \"--clips\" takes clips such as \"walk:0:1.2\", a name, a start and an end in seconds, not \"walk:1\".\n");

    app.write("content/models/cube.glb", test::TestFiles::readText(test::GltfFiles::getFolder() / "content/cube.glb"));
    EXPECT_EQ(run({"--clips", "walk:0:1"}, "models/cube.glb"), 1);
    EXPECT_NE(errors.str().find("holds 0 animations, while clips cut the one animation of a file."), std::string::npos) << errors.str();
}

} // namespace haylen::tools::model
