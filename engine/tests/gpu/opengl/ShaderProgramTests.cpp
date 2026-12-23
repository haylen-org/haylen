#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/opengl/Context.hpp"
#include "gpu/opengl/GlCallCounter.hpp"
#include "gpu/opengl/OpenGlTest.hpp"
#include "gpu/opengl/ShaderProgram.hpp"

namespace haylen::gpu::opengl {

class ShaderProgramTest : public OpenGlTest {
  protected:
    void SetUp() override {
        OpenGlTest::SetUp();

        if (IsSkipped()) {
            return;
        }

        opened.gl.load(*context, GetParam());
        opened.state.reset();
        const std::string header = GetParam() == Api::OpenGl ? "#version 430\n" : "#version 300 es\nprecision highp float;\n";
        vertex = header + "layout(std140) uniform tint { vec4 tints[2]; };\nin vec2 position;\nout vec4 shade;\nvoid main() { shade = tints[0] + tints[1]; gl_Position = vec4(position, 0.0, 1.0); }\n";
        fragment = header + "uniform highp sampler2D picture;\nin vec4 shade;\nout vec4 color;\nvoid main() { color = shade * texture(picture, vec2(0.5)); }\n";
    }

    // The sources that the program hands the driver, in the order it compiles its stages.
    static inline std::vector<std::string> compiled;
    static inline void (*sendSource)(Gl::Uint, Gl::Sizei, const char* const*, const Gl::Int*) = nullptr;

    static void recordSource(Gl::Uint shader, Gl::Sizei count, const char* const* sources, const Gl::Int* lengths) {
        compiled.emplace_back(sources[0], static_cast<std::size_t>(lengths[0]));
        sendSource(shader, count, sources, lengths);
    }

    void recordSources() {
        compiled.clear();
        sendSource = opened.gl.shaderSource;
        opened.gl.shaderSource = &recordSource;
    }

    [[nodiscard]] Device::ProgramDesc describe() const {
        return {.vertex = {.source = vertex}, .fragment = {.source = fragment}, .attributes = attributes, .blocks = blocks, .textures = textures, .samplers = samplers, .pairs = pairs, .label = "tinted"};
    }

    Context opened;
    std::string vertex;
    std::string fragment;
    std::array<Device::Attribute, 1> attributes{{{.location = 0, .name = "position"}}};
    std::array<Device::BlockBinding, 1> blocks{{{.slot = 2, .stages = {.vertex = true}, .size = 32, .glslName = "tint"}}};
    std::array<Device::TextureBinding, 1> textures{{{.slot = 0}}};
    std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    std::array<Device::TexturePair, 1> pairs{{{.texture = 0, .sampler = 0, .glslName = "picture"}}};
};

// The question whether a stage compiled or a program linked waits for the compiler of the driver, so a program asks it only once it finishes, and then once however many pipelines draw with it.
TEST_P(ShaderProgramTest, AsksTheDriverForItsResultOnlyOnceItFinishes) {
    GlCallCounter counter(opened.gl);
    counter.watch<&Gl::getShaderiv>();
    counter.watch<&Gl::getProgramiv>();
    ShaderProgram program(opened, describe(), false);
    EXPECT_EQ(counter.getCalls(), 0);

    program.finish();
    EXPECT_EQ(counter.getCalls(), 1);
    program.finish();
    EXPECT_EQ(counter.getCalls(), 1);
    EXPECT_TRUE(program.isCompiled());
}

// A new program stays in use after it sets its units, and the NVIDIA driver warns at a clear when the units of the program in use hold textures it cannot sample, such as a color target made after a program with a shadow sampler, so a clear runs with no program and the next draw uses its own again.
TEST_P(ShaderProgramTest, LeavesNoProgramInUseForAClear) {
    ShaderProgram program(opened, describe(), false);
    program.finish();
    GlCallCounter counter(opened.gl);
    counter.watch<&Gl::useProgram>();

    opened.state.prepareClear();
    EXPECT_EQ(counter.getCalls(), 1);
    opened.state.prepareClear();
    EXPECT_EQ(counter.getCalls(), 1);
    opened.state.useProgram(program.getName());
    EXPECT_EQ(counter.getCalls(), 2);
}

// A block that the program lacks, as a block that the linker removed, takes no binding point and reads nothing, while the others take the binding points of their slots.
TEST_P(ShaderProgramTest, BindsOnlyTheUniformBlocksThatTheProgramHas) {
    const std::array<Device::BlockBinding, 2> named{{blocks[0], {.slot = 5, .stages = {.fragment = true}, .size = 16, .glslName = "removed"}}};
    Device::ProgramDesc desc = describe();
    desc.blocks = named;
    GlCallCounter counter(opened.gl);
    counter.watch<&Gl::uniformBlockBinding>();

    ShaderProgram program(opened, desc, false);
    program.finish();
    EXPECT_EQ(counter.getCalls(), 1);
    ASSERT_NE(program.findBlock(2), nullptr);
    EXPECT_TRUE(program.findBlock(2)->active);
    EXPECT_EQ(program.findBlock(2)->size, 32U);
    ASSERT_NE(program.findBlock(5), nullptr);
    EXPECT_FALSE(program.findBlock(5)->active);
    EXPECT_EQ(program.findBlock(0), nullptr);
}

TEST_P(ShaderProgramTest, GivesEachTexturePairTheUnitOfItsIndex) {
    ShaderProgram program(opened, describe(), false);
    program.finish();
    ASSERT_EQ(program.getUnits().size(), 1U);
    EXPECT_EQ(program.getUnits()[0].texture, 0U);
    EXPECT_EQ(program.getUnits()[0].target, Gl::kTexture2d);
}

TEST_P(ShaderProgramTest, NamesTheStageThatDidNotCompile) {
    fragment = "#version 300 es\nvoid main() { broken }\n";

    try {
        ShaderProgram program(opened, describe(), false);
        program.finish();
        FAIL() << "The program compiled.";
    } catch (const std::runtime_error& error) {
        EXPECT_TRUE(std::string(error.what()).starts_with("The fragment stage of the program \"tinted\" did not compile:")) << error.what();
    }
}

// Every pipeline of a program that did not compile fails with the same sentence.
TEST_P(ShaderProgramTest, FailsEveryTimeWithTheSentenceOfTheFirstFailure) {
    fragment = "#version 300 es\nvoid main() { broken }\n";
    ShaderProgram program(opened, describe(), false);
    std::string first;
    try {
        program.finish();
    } catch (const std::runtime_error& error) {
        first = error.what();
    }

    EXPECT_FALSE(first.empty());
    try {
        program.finish();
        FAIL() << "The program compiled.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(error.what(), first);
    }
}

// A multisampled texture slot binds its unit to the target of multisampled textures, while the device decides by its capability whether a program takes such a slot at all.
TEST_P(ShaderProgramTest, GivesAMultisampledTextureTheTargetOfMultisampledTextures) {
    textures[0].multisampled = true;
    ShaderProgram program(opened, describe(), false);
    program.finish();
    ASSERT_EQ(program.getUnits().size(), 1U);
    EXPECT_EQ(program.getUnits()[0].target, Gl::kTexture2dMultisample);
}

// A program that flips rows, as a context without clip control makes, runs the vertex stage of the package under another name and keeps the blocks and the units that the package declares.
TEST_P(ShaderProgramTest, KeepsTheBlocksAndUnitsOfAVertexStageThatFlipsRows) {
    ShaderProgram program(opened, describe(), true);
    program.finish();
    ASSERT_NE(program.findBlock(2), nullptr);
    EXPECT_TRUE(program.findBlock(2)->active);
    ASSERT_EQ(program.getUnits().size(), 1U);
    EXPECT_EQ(program.getUnits()[0].texture, 0U);
}

// The vertex stage of a material calls a function of the shader library named `haylen_vertex_main` from its entry point, which the stage that flips rows renames without meeting it.
TEST_P(ShaderProgramTest, FlipsTheRowsOfAVertexStageThatCallsTheVertexFunctionOfTheShaderLibrary) {
    const std::string header = GetParam() == Api::OpenGl ? "#version 430\n" : "#version 300 es\nprecision highp float;\n";
    vertex = header + "layout(std140) uniform tint { vec4 tints[2]; };\nin vec2 position;\nout vec4 shade;\nvoid haylen_vertex_main() { shade = tints[0] + tints[1]; gl_Position = vec4(position, 0.0, 1.0); }\nvoid main() { haylen_vertex_main(); }\n";
    ShaderProgram program(opened, describe(), true);
    program.finish();
    ASSERT_NE(program.findBlock(2), nullptr);
    EXPECT_TRUE(program.findBlock(2)->active);
}

TEST_P(ShaderProgramTest, NamesTheProgramWhoseFlippingVertexStageHasNoVersionLine) {
    vertex = "void main() { gl_Position = vec4(0.0); }\n";

    try {
        ShaderProgram program(opened, describe(), true);
        program.finish();
        FAIL() << "The program compiled.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The vertex stage of the program \"tinted\" does not start with its version line.");
    }
}

// The fragment stage of a program that flips rows reads which face it draws through the sign of the turn, which the vertex stage hands it in a flat varying declared after the extensions of the package, so the fragment stage gains no uniform, which some drivers count after the registers of its uniform blocks.
TEST_P(ShaderProgramTest, ReadsTheFaceOfAFragmentStageThatFlipsRowsThroughAVaryingAfterItsExtensions) {
    const std::string version = GetParam() == Api::OpenGl ? "#version 430\n" : "#version 300 es\n";
    const std::string precision = GetParam() == Api::OpenGl ? "" : "precision highp float;\n";
    fragment = version + "#extension all : warn\n" + precision + "uniform highp sampler2D picture;\nin vec4 shade;\nout vec4 color;\nvoid main() { color = gl_FrontFacing ? shade * texture(picture, vec2(0.5)) : vec4(0.0); }\n";
    recordSources();
    ShaderProgram program(opened, describe(), true);
    program.finish();
    ASSERT_EQ(program.getUnits().size(), 1U);
    EXPECT_EQ(program.getUnits()[0].texture, 0U);

    ASSERT_EQ(compiled.size(), 2U);
    EXPECT_NE(compiled[0].find("flat out highp float haylen_facing_flip;"), std::string::npos);
    EXPECT_NE(compiled[1].find("flat in highp float haylen_facing_flip;"), std::string::npos);
    EXPECT_EQ(compiled[1].find("uniform highp float"), std::string::npos);
}

// A program that flips rows hands no varying of the turn to a fragment stage that never reads which face it draws.
TEST_P(ShaderProgramTest, AddsNoVaryingToAFragmentStageThatReadsNoFace) {
    recordSources();
    ShaderProgram program(opened, describe(), true);
    program.finish();
    ASSERT_EQ(compiled.size(), 2U);
    EXPECT_EQ(compiled[0].find("haylen_facing_flip"), std::string::npos);
    EXPECT_EQ(compiled[1], fragment);
}

TEST_P(ShaderProgramTest, NamesTheProgramWhoseFacingFragmentStageHasNoVersionLine) {
    fragment = "void main() { gl_FragColor = gl_FrontFacing ? vec4(1.0) : vec4(0.0); }\n";

    try {
        ShaderProgram program(opened, describe(), true);
        program.finish();
        FAIL() << "The program compiled.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The fragment stage of the program \"tinted\" does not start with its version line.");
    }
}

INSTANTIATE_TEST_SUITE_P(Flavours, ShaderProgramTest, ::testing::Values(Api::OpenGl, Api::OpenGlEs), OpenGlTest::getFlavourName);

} // namespace haylen::gpu::opengl
