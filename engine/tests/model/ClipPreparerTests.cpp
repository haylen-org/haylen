#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/io/Package.hpp"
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
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/models/walker.glb", test::TestFiles::toText(glb));
    }

    int run(std::vector<std::string> arguments, const std::string& model = "models/walker.glb") {
        output.str("");
        errors.str("");
        arguments.insert(arguments.begin(), {"prepare", "--app", app.getPath().generic_string(), "--model", model});
        return ModelTool(output, errors).run(arguments);
    }

    [[nodiscard]] gltf::Document read(const std::string& model = "models/walker.glb") const {
        const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
        return gltf::Reader::read(*package, model);
    }

    static std::vector<float> readTimes(const gltf::Document& document, std::size_t animation, std::size_t channel) {
        const gltf::Animation& source = document.animations.at(animation);
        return gltf::AccessorReader::readFloats(document, source.samplers.at(source.channels.at(channel).sampler).input);
    }

    static std::vector<float> readValues(const gltf::Document& document, std::size_t animation, std::size_t channel) {
        const gltf::Animation& source = document.animations.at(animation);
        return gltf::AccessorReader::readFloats(document, source.samplers.at(source.channels.at(channel).sampler).output);
    }

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

TEST_F(ClipPreparerTest, CutsTheOneAnimationIntoNamedClipsThatStartAtZero) {
    ASSERT_EQ(run({"--clips", "walk:0:1,turn: left:0.5:2"}), 0) << errors.str();

    const gltf::Document document = read();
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
    const gltf::Document document = read();
    ASSERT_EQ(document.animations.at(0).channels.size(), 1U);
    EXPECT_EQ(document.animations[0].channels[0].path, gltf::Animation::Path::Rotation);

    ASSERT_EQ(run({"--tracks", "scale"}), 0) << errors.str();
    EXPECT_TRUE(read().animations.empty());
}

TEST_F(ClipPreparerTest, ResamplesAtAFixedRateAndDropsTheKeysThatTheOthersBringBack) {
    ASSERT_EQ(run({"--sample-rate", "10"}), 0) << errors.str();
    EXPECT_EQ(readTimes(read(), 0, 0).size(), 21U);

    ASSERT_EQ(run({"--max-error", "0.001"}), 0) << errors.str();
    const gltf::Document document = read();
    EXPECT_EQ(readTimes(document, 0, 0).size(), 3U);
    EXPECT_FLOAT_EQ(document.getDuration(0), 2.0F);
}

TEST_F(ClipPreparerTest, KeepsTheLengthOfAClipWhoseTracksRestBeforeItsEnd) {
    ASSERT_EQ(run({"--in-place", "--tracks", "translation", "--clips", "rest:0:1", "--max-error", "0.5"}), 0) << errors.str();
    EXPECT_FLOAT_EQ(read().getDuration(0), 1.0F);
}

TEST_F(ClipPreparerTest, KeepsThePropertiesThatPointersNameAndCubicSplines) {
    for (const char* file : {"animation-pointer.glb", "character.glb"}) {
        app.write(std::string("content/models/") + file, test::TestFiles::readText(test::GltfFiles::getFolder() / "content" / file));
        const std::string model = std::string("models/") + file;
        const gltf::Document before = read(model);
        ASSERT_EQ(run({"--clips", "half:0:0.5"}, model), 0) << errors.str();

        const gltf::Document document = read(model);
        ASSERT_EQ(document.animations.size(), 1U) << file;
        ASSERT_EQ(document.animations[0].channels.size(), before.animations[0].channels.size()) << file;
        EXPECT_FLOAT_EQ(document.getDuration(0), 0.5F) << file;
        for (std::size_t channel = 0; channel < before.animations[0].channels.size(); ++channel) {
            EXPECT_EQ(document.animations[0].channels[channel].pointer, before.animations[0].channels[channel].pointer) << file;
        }
    }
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
