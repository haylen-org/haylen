#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu {

class GpuDrawTest : public test::GpuFixture {
  protected:
    static constexpr int kSize = 8;

    // A vertex of the color program: its position in clip space with its depth, and its color.
    struct Vertex {
        float x = 0.0F;
        float y = 0.0F;
        float z = 0.0F;
        math::Color color;
    };

    // The uniforms of the color program: the offset of the draw and its tint.
    struct ColorParams {
        std::array<float, 4> offset{};
        std::array<float, 4> tint{1.0F, 1.0F, 1.0F, 1.0F};
    };

    void SetUp() override {
        GpuFixture::SetUp();

        if (!IsSkipped() && !HasFatalFailure()) {
            target = makeTarget(kSize, kSize);
        }
    }

    // A pipeline of the color program, with an offset per instance when the program is the instanced one.
    [[nodiscard]] Device::Pipeline makeColorPipeline(std::string_view name, Device::Primitive primitive = Device::Primitive::Triangles, Device::IndexType indexType = Device::IndexType::None) {
        std::vector<Device::VertexBufferLayout> buffers{{.stride = sizeof(Vertex)}};
        std::vector<Device::VertexAttribute> attributes{{.location = attribute(name, "position"), .format = Device::VertexFormat::Float3}, {.location = attribute(name, "color0"), .offset = 12, .format = Device::VertexFormat::Float4}};
        if (name == "instanced") {
            buffers.push_back({.stride = 8, .perInstance = true});
            attributes.push_back({.location = attribute(name, "instance_offset"), .buffer = 1, .format = Device::VertexFormat::Float2});
        }

        const std::array<Device::ColorTarget, 1> colors{};
        return device().makePipeline({.program = program(name), .buffers = buffers, .attributes = attributes, .primitive = primitive, .indexType = indexType, .colors = colors, .label = "haylen-test-color"});
    }

    [[nodiscard]] Device::Buffer makeVertices(std::span<const Vertex> vertices, Device::BufferUpdate update = Device::BufferUpdate::Immutable) {
        if (update == Device::BufferUpdate::Immutable) {
            return device().makeBuffer({.data = std::as_bytes(vertices), .usage = {.vertex = true}, .label = "haylen-test-vertices"});
        }

        return device().makeBuffer({.size = vertices.size_bytes(), .usage = {.vertex = true}, .update = update, .label = "haylen-test-vertices"});
    }

    void beginPass() {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        device().beginPass({.colors = colors, .label = "haylen-test-draw"});
    }

    void applyColorParams(const ColorParams& params) {
        device().applyUniforms(0, std::as_bytes(std::span(&params, 1)));
    }

    // The objects of the tests of indirect draws: a corner of the target drawn as instances, and the corners of the target drawn with indices.
    struct IndirectScene {
        Device::Pipeline instanced;
        Device::Pipeline indexed;
        Device::Buffer corner;
        Device::Buffer offsets;
        Device::Buffer corners;
        Device::Buffer indices;
    };

    void applyInstances(const IndirectScene& scene) {
        device().applyPipeline(scene.instanced);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = scene.corner;
        bindings.vertexBuffers[1] = scene.offsets;
        device().applyBindings(bindings);
    }

    void applyIndices(const IndirectScene& scene) {
        device().applyPipeline(scene.indexed);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = scene.corners;
        bindings.indexBuffer = scene.indices;
        device().applyBindings(bindings);
        applyColorParams({});
    }

    [[nodiscard]] Pixels finish() {
        device().endPass();
        device().commit();
        return read(target, kSize, kSize);
    }

    // A square over the whole target as two triangles, and as four corners for strips and indices. The small triangles of the tests sit in the top-left corner, where the pixels at 0, 1 lie inside them.
    static constexpr std::array<Vertex, 6> kSquare{{
        {-1.0F, -1.0F, 0.0F, {1.0F, 0.0F, 0.0F, 1.0F}},
        {1.0F, -1.0F, 0.0F, {1.0F, 0.0F, 0.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {1.0F, 0.0F, 0.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {1.0F, 0.0F, 0.0F, 1.0F}},
        {1.0F, -1.0F, 0.0F, {1.0F, 0.0F, 0.0F, 1.0F}},
        {1.0F, 1.0F, 0.0F, {1.0F, 0.0F, 0.0F, 1.0F}},
    }};
    static constexpr std::array<Vertex, 4> kCorners{{
        {-1.0F, -1.0F, 0.0F, {0.0F, 1.0F, 0.0F, 1.0F}},
        {1.0F, -1.0F, 0.0F, {0.0F, 1.0F, 0.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {0.0F, 1.0F, 0.0F, 1.0F}},
        {1.0F, 1.0F, 0.0F, {0.0F, 1.0F, 0.0F, 1.0F}},
    }};

    Device::Image target;
};

// Triangles and a strip of the vertex buffer cover the target, with the color of their vertices.
TEST_P(GpuDrawTest, DrawsTrianglesAndStripsFromVertexBuffers) {
    const Device::Pipeline triangles = makeColorPipeline("color");
    const Device::Pipeline strip = makeColorPipeline("color", Device::Primitive::TriangleStrip);
    const Device::Buffer square = makeVertices(kSquare);
    const Device::Buffer corners = makeVertices(kCorners);

    beginPass();
    device().applyPipeline(triangles);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = square;
    device().applyBindings(bindings);
    applyColorParams({});
    device().draw(0, 6, 1);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize) / 2.0F});
    device().applyPipeline(strip);
    bindings.vertexBuffers[0] = corners;
    device().applyBindings(bindings);
    applyColorParams({});
    device().draw(0, 4, 1);
    const Pixels pixels = finish();

    EXPECT_TRUE(isNear(pixels.at(4, 1), {0.0F, 1.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(4, 6), {1.0F, 0.0F, 0.0F, 1.0F}));

    for (const Device::Buffer buffer : {square, corners}) {
        device().destroy(buffer);
    }

    device().destroy(triangles);
    device().destroy(strip);
}

// A program and a pipeline made while a pass draws leave the pipeline that the pass applied as it was, so the uniforms and the draw that follow reach that pipeline.
TEST_P(GpuDrawTest, KeepsTheAppliedPipelineWhileOtherObjectsAreMade) {
    const Device::Pipeline triangles = makeColorPipeline("color");
    const Device::Buffer square = makeVertices(kSquare);

    beginPass();
    device().applyPipeline(triangles);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = square;
    device().applyBindings(bindings);
    const Device::Pipeline instanced = makeColorPipeline("instanced");
    applyColorParams({});
    device().draw(0, 6, 1);
    const Pixels pixels = finish();

    EXPECT_TRUE(isNear(pixels.at(4, 4), {1.0F, 0.0F, 0.0F, 1.0F}));
    device().destroy(square);
    device().destroy(instanced);
    device().destroy(triangles);
}

// Indices of 16 and 32 bits pick the corners of the square, from an offset into the index buffer.
TEST_P(GpuDrawTest, DrawsIndexedTrianglesOfBothIndexSizes) {
    const Device::Buffer corners = makeVertices(kCorners);
    const std::array<std::uint16_t, 8> shortIndices{9, 9, 0, 1, 2, 2, 1, 3};
    const std::array<std::uint32_t, 8> longIndices{9, 9, 0, 1, 2, 2, 1, 3};
    const Device::Buffer shortBuffer = device().makeBuffer({.data = std::as_bytes(std::span(shortIndices)), .usage = {.index = true}, .label = "haylen-test-short-indices"});
    const Device::Buffer longBuffer = device().makeBuffer({.data = std::as_bytes(std::span(longIndices)), .usage = {.index = true}, .label = "haylen-test-long-indices"});

    for (const Device::IndexType type : {Device::IndexType::Uint16, Device::IndexType::Uint32}) {
        const Device::Pipeline pipeline = makeColorPipeline("color", Device::Primitive::Triangles, type);
        const bool shortType = type == Device::IndexType::Uint16;
        beginPass();
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = corners;
        bindings.indexBuffer = shortType ? shortBuffer : longBuffer;
        bindings.indexOffset = shortType ? 2 : 4;
        device().applyBindings(bindings);
        applyColorParams({});
        device().draw(1, 6, 1);
        const Pixels pixels = finish();
        EXPECT_TRUE(isNear(pixels.at(0, 0), {0.0F, 1.0F, 0.0F, 1.0F})) << static_cast<int>(type);
        EXPECT_TRUE(isNear(pixels.at(7, 7), {0.0F, 1.0F, 0.0F, 1.0F})) << static_cast<int>(type);
        device().destroy(pipeline);
    }

    for (const Device::Buffer buffer : {corners, shortBuffer, longBuffer}) {
        device().destroy(buffer);
    }
}

// Every instance of a draw takes its own offset from the buffer that steps per instance.
TEST_P(GpuDrawTest, DrawsInstancesWithTheirOwnAttributes) {
    const Device::Pipeline pipeline = makeColorPipeline("instanced");
    const std::array<Vertex, 3> corner{{
        {-1.0F, 0.5F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
        {-0.5F, 0.5F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
    }};
    const std::array<float, 4> offsets{0.0F, 0.0F, 1.5F, -1.5F};
    const Device::Buffer vertices = makeVertices(corner);
    const Device::Buffer instances = device().makeBuffer({.data = std::as_bytes(std::span(offsets)), .usage = {.vertex = true}, .label = "haylen-test-instances"});

    beginPass();
    device().applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    bindings.vertexBuffers[1] = instances;
    device().applyBindings(bindings);
    device().draw(0, 3, 2);
    const Pixels pixels = finish();

    EXPECT_TRUE(isNear(pixels.at(0, 1), {0.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(6, 7), {0.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(6, 0), math::Color::black()));
    device().destroy(vertices);
    device().destroy(instances);
    device().destroy(pipeline);
}

// Indirect draws cover the same pixels as the draws that name their counts, whether the device runs their records as one command or one each, and a count that the device reads from a buffer draws only that many of them.
TEST_P(GpuDrawTest, DrawsIndirectRecordsAsTheDrawsThatNameTheirCounts) {
    if (!capabilities().indirectBuffers) {
        GTEST_SKIP() << "The device reads no indirect arguments, as OpenGL ES 3.0 and WebGL2 do.";
    }

    const std::array<Vertex, 3> corner{{
        {-1.0F, 0.5F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
        {-0.5F, 0.5F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
    }};
    const std::array<float, 4> offsets{0.0F, 0.0F, 1.5F, -1.5F};
    const std::array<std::uint16_t, 6> indices{0, 1, 2, 2, 1, 3};
    const std::array<std::uint32_t, 8> plainRecords{3, 1, 0, 0, 3, 2, 0, 0};
    const std::array<std::uint32_t, 5> indexedRecords{3, 1, 3, 0, 0};
    const std::array<std::uint32_t, 1> drawn{1};
    const IndirectScene scene{
        .instanced = makeColorPipeline("instanced"),
        .indexed = makeColorPipeline("color", Device::Primitive::Triangles, Device::IndexType::Uint16),
        .corner = makeVertices(corner),
        .offsets = device().makeBuffer({.data = std::as_bytes(std::span(offsets)), .usage = {.vertex = true}, .label = "haylen-test-instances"}),
        .corners = makeVertices(kCorners),
        .indices = device().makeBuffer({.data = std::as_bytes(std::span(indices)), .usage = {.index = true}, .label = "haylen-test-indices"}),
    };
    const Device::Buffer plain = device().makeBuffer({.data = std::as_bytes(std::span(plainRecords)), .usage = {.indirect = true}, .label = "haylen-test-plain-records"});
    const Device::Buffer indexed = device().makeBuffer({.data = std::as_bytes(std::span(indexedRecords)), .usage = {.indirect = true}, .label = "haylen-test-indexed-records"});
    const Device::Buffer count = device().makeBuffer({.data = std::as_bytes(std::span(drawn)), .usage = {.indirect = true}, .label = "haylen-test-count"});

    beginPass();
    applyInstances(scene);
    device().draw(0, 3, 1);
    device().draw(0, 3, 2);
    applyIndices(scene);
    device().draw(3, 3, 1);
    const Pixels named = finish();

    beginPass();
    applyInstances(scene);
    device().drawIndirect({.arguments = plain, .count = 2});
    applyIndices(scene);
    device().drawIndirect({.arguments = indexed});
    const Pixels read = finish();
    EXPECT_TRUE(isNear(read.at(0, 1), {0.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(read.at(6, 7), {0.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(read.at(7, 0), {0.0F, 1.0F, 0.0F, 1.0F}));
    EXPECT_EQ(read.bytes, named.bytes);

    if (capabilities().indirectDrawCount) {
        beginPass();
        applyInstances(scene);
        device().draw(0, 3, 1);
        const Pixels first = finish();

        beginPass();
        applyInstances(scene);
        device().drawIndirect({.arguments = plain, .count = 2, .countBuffer = count});
        const Pixels counted = finish();
        EXPECT_TRUE(isNear(counted.at(6, 7), math::Color::black()));
        EXPECT_EQ(counted.bytes, first.bytes);
    }

    // A record that starts its instances at the second one draws that instance alone.
    if (capabilities().indirectFirstInstance) {
        const std::array<std::uint32_t, 4> laterRecord{3, 1, 0, 1};
        const Device::Buffer later = device().makeBuffer({.data = std::as_bytes(std::span(laterRecord)), .usage = {.indirect = true}, .label = "haylen-test-later-record"});
        beginPass();
        applyInstances(scene);
        device().drawIndirect({.arguments = later});
        const Pixels second = finish();
        EXPECT_TRUE(isNear(second.at(6, 7), {0.0F, 0.0F, 1.0F, 1.0F}));
        EXPECT_TRUE(isNear(second.at(0, 1), math::Color::black()));
        device().destroy(later);
    }

    for (const Device::Buffer buffer : {scene.corner, scene.offsets, scene.corners, scene.indices, plain, indexed, count}) {
        device().destroy(buffer);
    }

    device().destroy(scene.instanced);
    device().destroy(scene.indexed);
}

// A bundle draws the pixels of the calls it recorded in every pass that runs it, from the contents that its buffers hold when it runs.
TEST_P(GpuDrawTest, DrawsTheCallsOfABundleInEveryPassThatRunsIt) {
    const std::array<Vertex, 3> corner{{
        {-1.0F, 0.5F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
        {-0.5F, 0.5F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {0.0F, 0.0F, 1.0F, 1.0F}},
    }};
    const std::array<float, 4> offsets{0.0F, 0.0F, 1.5F, -1.5F};
    const std::array<std::uint16_t, 6> indices{0, 1, 2, 2, 1, 3};
    const IndirectScene scene{
        .instanced = makeColorPipeline("instanced"),
        .indexed = makeColorPipeline("color", Device::Primitive::Triangles, Device::IndexType::Uint16),
        .corner = makeVertices(corner),
        .offsets = device().makeBuffer({.data = std::as_bytes(std::span(offsets)), .usage = {.vertex = true}, .label = "haylen-test-instances"}),
        .corners = makeVertices(kCorners),
        .indices = device().makeBuffer({.data = std::as_bytes(std::span(indices)), .usage = {.index = true}, .label = "haylen-test-indices"}),
    };
    std::vector<std::byte> blocks(Device::kUniformBufferAlignment);
    const ColorParams plain{};
    std::memcpy(blocks.data(), &plain, sizeof(plain));
    const Device::Buffer uniforms = device().makeBuffer({.data = blocks, .usage = {.uniform = true}, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-uniforms"});

    beginPass();
    applyInstances(scene);
    device().draw(0, 3, 2);
    applyIndices(scene);
    device().draw(3, 3, 1);
    const Pixels named = finish();

    const std::array<Device::PixelFormat, 1> formats{Device::PixelFormat::Rgba8};
    device().beginBundle({.colors = formats, .label = "haylen-test-bundle"});
    applyInstances(scene);
    device().draw(0, 3, 2);
    device().applyPipeline(scene.indexed);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = scene.corners;
    bindings.indexBuffer = scene.indices;
    bindings.uniformBuffers[0] = {.buffer = uniforms};
    device().applyBindings(bindings);
    device().draw(3, 3, 1);
    const Device::Bundle bundle = device().endBundle();

    for (int frame = 0; frame < 2; ++frame) {
        beginPass();
        device().runBundle(bundle);
        const Pixels run = finish();
        EXPECT_TRUE(isNear(run.at(0, 1), {0.0F, 0.0F, 1.0F, 1.0F}));
        EXPECT_TRUE(isNear(run.at(7, 0), {0.0F, 1.0F, 0.0F, 1.0F}));
        EXPECT_EQ(run.bytes, named.bytes);
    }

    const ColorParams magenta{.tint = {1.0F, 0.0F, 1.0F, 1.0F}};
    device().writeBuffer(uniforms, 0, std::as_bytes(std::span(&magenta, 1)));
    beginPass();
    device().runBundle(bundle);
    const Pixels tinted = finish();
    EXPECT_TRUE(isNear(tinted.at(0, 1), {0.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(tinted.at(7, 0), math::Color::black()));

    device().destroy(bundle);
    for (const Device::Buffer buffer : {scene.corner, scene.offsets, scene.corners, scene.indices, uniforms}) {
        device().destroy(buffer);
    }

    device().destroy(scene.instanced);
    device().destroy(scene.indexed);
}

// Each draw reads the uniforms applied for it, so two draws of one buffer land apart in their own tints.
TEST_P(GpuDrawTest, AppliesUniformsPerDraw) {
    const Device::Pipeline pipeline = makeColorPipeline("color");
    const std::array<Vertex, 3> corner{{
        {-1.0F, 0.5F, 0.0F, {1.0F, 1.0F, 1.0F, 1.0F}},
        {-0.5F, 0.5F, 0.0F, {1.0F, 1.0F, 1.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {1.0F, 1.0F, 1.0F, 1.0F}},
    }};
    const Device::Buffer vertices = makeVertices(corner);

    beginPass();
    device().applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    device().applyBindings(bindings);
    applyColorParams({.tint = {1.0F, 0.0F, 0.0F, 1.0F}});
    device().draw(0, 3, 1);
    applyColorParams({.offset = {1.5F, -1.5F, 0.0F, 0.0F}, .tint = {0.0F, 1.0F, 0.0F, 1.0F}});
    device().draw(0, 3, 1);
    const Pixels pixels = finish();

    EXPECT_TRUE(isNear(pixels.at(0, 1), {1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(6, 7), {0.0F, 1.0F, 0.0F, 1.0F}));
    device().destroy(vertices);
    device().destroy(pipeline);
}

// A uniform block keeps its values for the draws of its pipeline while the blocks applied after it fill more upload memory than any device keeps at once.
TEST_P(GpuDrawTest, KeepsUniformBlocksWhileLaterBlocksFillTheUploadMemory) {
    static constexpr int kLaterBlocks = 20000;
    const Device::Pipeline pipeline = makeColorPipeline("tinted");
    const std::array<Vertex, 3> corner{{
        {-1.0F, 0.5F, 0.0F, {1.0F, 1.0F, 1.0F, 1.0F}},
        {-0.5F, 0.5F, 0.0F, {1.0F, 1.0F, 1.0F, 1.0F}},
        {-1.0F, 1.0F, 0.0F, {1.0F, 1.0F, 1.0F, 1.0F}},
    }};
    const Device::Buffer vertices = makeVertices(corner);
    const std::array<float, 4> move{1.5F, -1.5F, 0.0F, 0.0F};
    const std::array<float, 4> red{1.0F, 0.0F, 0.0F, 1.0F};
    const std::array<float, 4> green{0.0F, 1.0F, 0.0F, 1.0F};

    beginPass();
    device().applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    device().applyBindings(bindings);
    device().applyUniforms(0, std::as_bytes(std::span(move)));

    for (int index = 0; index < kLaterBlocks; ++index) {
        device().applyUniforms(1, std::as_bytes(std::span(red)));
    }

    device().applyUniforms(1, std::as_bytes(std::span(green)));
    device().draw(0, 3, 1);
    const Pixels pixels = finish();

    EXPECT_TRUE(isNear(pixels.at(6, 7), {0.0F, 1.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(0, 1), math::Color::black()));
    device().destroy(vertices);
    device().destroy(pipeline);
}

// Every device hands its calls to the rules that all devices share, so it refuses a call against each class of them.
TEST_P(GpuDrawTest, RefusesACallAgainstEachClassOfRules) {
    using Rule = ContractError::Rule;
    const std::array<std::byte, 16> bytes{};
    const Device::Buffer stream = device().makeBuffer({.size = 16, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-refused"});
    const Device::Image dynamic = makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-refused"});
    const std::array<Device::ImageWrite, 1> writes{{{.image = target, .region = {0, 0, 2, 2}, .pixels = bytes}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = -1}}};
    const std::array<Device::ColorTarget, Device::kMaxColorTargets + 1> colors{};
    const std::array<Device::ColorAttachment, 1> attachments{{{.image = dynamic}}};

    struct Refusal {
        std::string_view call;
        Rule rule;
        std::function<void()> run;
    };
    // clang-format off
    const std::array<Refusal, 10> refusals{{
        {"makeBuffer", Rule::Buffer, [&] { static_cast<void>(device().makeBuffer({.size = 64, .label = "haylen-test-unused"})); }},
        {"writeBuffer", Rule::BufferWrite, [&] { device().writeBuffer(stream, 2, std::span(bytes).first(4)); }},
        {"makeImage", Rule::Image, [&] { static_cast<void>(device().makeImage({.type = Device::TextureType::Cube, .width = 4, .height = 8, .layers = 6, .kind = Device::ImageKind::RenderTarget})); }},
        {"writeImages", Rule::ImageWrite, [&] { device().writeImages(writes); }},
        {"makeSampler", Rule::Sampler, [&] { static_cast<void>(device().makeSampler({.minLod = 2.0F, .maxLod = 1.0F})); }},
        {"makeProgram", Rule::Program, [&] { static_cast<void>(device().makeProgram({.samplers = samplers, .label = "haylen-test-slot"})); }},
        {"makePipeline", Rule::Pipeline, [&] { static_cast<void>(device().makePipeline({.program = program("plane"), .colors = colors, .label = "haylen-test-colors"})); }},
        {"beginPass", Rule::PassAttachments, [&] { device().beginPass({.colors = attachments}); }},
        {"draw", Rule::PassOrder, [&] { device().draw(0, 3, 1); }},
        {"removeSurface", Rule::Surface, [&] { device().removeSurface(0); }},
    }};
    // clang-format on
    for (const Refusal& refusal : refusals) {
        EXPECT_EQ(test::ContractRule::of(refusal.run), refusal.rule) << refusal.call;
    }

    device().destroy(stream);
}

// A frame without a surface, such as one of an app in the background, draws nothing into the swapchain, while its draws there keep the rules that they keep on a surface.
TEST_P(GpuDrawTest, DrawsNothingIntoTheSwapchainWithoutASurface) {
    if (offscreen().getSurface().has_value()) {
        device().detachSurface();
    }

    const std::array<Device::VertexBufferLayout, 1> buffers{{{.stride = sizeof(Vertex)}}};
    const std::array<Device::VertexAttribute, 2> attributes{{{.location = attribute("color", "position"), .format = Device::VertexFormat::Float3}, {.location = attribute("color", "color0"), .offset = 12, .format = Device::VertexFormat::Float4}}};
    const std::array<Device::ColorTarget, 1> colors{};
    const Device::Pipeline swapchain = device().makePipeline({.program = program("color"), .buffers = buffers, .attributes = attributes, .colors = colors, .swapchain = true, .label = "haylen-test-swapchain"});
    const Device::Buffer square = makeVertices(kSquare);

    device().beginPass({.load = Device::Load::Clear, .label = "haylen-test-swapchain"});
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    EXPECT_EQ(test::ContractRule::of([&] { device().draw(0, 6, 1); }), gpu::ContractError::Rule::PipelineState);
    device().applyPipeline(swapchain);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = square;
    device().applyBindings(bindings);
    applyColorParams({});
    device().draw(0, 6, 1);
    device().endPass();
    device().commit();

    EXPECT_FALSE(device().isLost());
    device().destroy(square);
    device().destroy(swapchain);
}

// A line across the middle of the target lights the pixels it passes.
TEST_P(GpuDrawTest, DrawsLines) {
    const Device::Pipeline pipeline = makeColorPipeline("color", Device::Primitive::Lines);
    const float middle = 1.0F / static_cast<float>(kSize);
    const std::array<Vertex, 2> line{{{-1.0F, middle, 0.0F, math::Color::white()}, {1.0F, middle, 0.0F, math::Color::white()}}};
    const Device::Buffer vertices = makeVertices(line);

    beginPass();
    device().applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    device().applyBindings(bindings);
    applyColorParams({});
    device().draw(0, 2, 1);
    const Pixels pixels = finish();

    int lit = 0;
    for (int x = 0; x < kSize; ++x) {
        lit += pixels.at(x, 3).r > 0.5F ? 1 : 0;
    }

    EXPECT_GE(lit, kSize - 1);
    EXPECT_TRUE(isNear(pixels.at(4, 0), math::Color::black()));
    device().destroy(vertices);
    device().destroy(pipeline);
}

// A line strip lights the pixels between each of its corners and the next, and points light one pixel each.
TEST_P(GpuDrawTest, DrawsLineStripsAndPoints) {
    const Device::Pipeline strip = makeColorPipeline("color", Device::Primitive::LineStrip);
    const Device::Pipeline points = makeColorPipeline("points", Device::Primitive::Points);
    // clang-format off
    const auto place = [](int x, int y) {
        const float pixel = 2.0F / static_cast<float>(kSize);
        return Vertex{(static_cast<float>(x) + 0.5F) * pixel - 1.0F, 1.0F - (static_cast<float>(y) + 0.5F) * pixel, 0.5F, math::Color::white()};
    };
    // clang-format on
    const std::array<Vertex, 5> marks{place(0, 0), place(6, 0), place(6, 5), place(1, 3), place(3, 6)};
    const Device::Buffer vertices = makeVertices(marks);

    beginPass();
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    device().applyPipeline(strip);
    device().applyBindings(bindings);
    applyColorParams({});
    device().draw(0, 3, 1);
    device().applyPipeline(points);
    device().applyBindings(bindings);
    device().draw(3, 2, 1);
    const Pixels pixels = finish();

    for (const auto& [x, y] : {std::pair{3, 0}, std::pair{6, 3}, std::pair{1, 3}, std::pair{3, 6}}) {
        EXPECT_TRUE(isNear(pixels.at(x, y), math::Color::white())) << "Pixel " << x << ", " << y;
    }

    for (const auto& [x, y] : {std::pair{3, 3}, std::pair{1, 4}, std::pair{2, 3}, std::pair{3, 5}, std::pair{4, 6}}) {
        EXPECT_TRUE(isNear(pixels.at(x, y), math::Color::black())) << "Pixel " << x << ", " << y;
    }

    device().destroy(vertices);
    device().destroy(strip);
    device().destroy(points);
}

// Every vertex format feeds the shader the values that its bytes hold, and the values that it lacks are 0 with 1 in the last one.
TEST_P(GpuDrawTest, FeedsTheValuesOfEveryVertexFormat) {
    struct Case {
        Device::VertexFormat format = Device::VertexFormat::Float;
        std::array<std::uint32_t, 4> words{};
        std::array<float, 4> expected{};
        std::string_view program = "checked";
    };

    // The half floats 0x3800 is 0.5, 0xC000 is -2, 0x3C00 is 1 and 0x3400 is 0.25.
    static constexpr std::array<Case, 17> kCases{{
        {Device::VertexFormat::Float, {std::bit_cast<std::uint32_t>(2.5F)}, {2.5F, 0.0F, 0.0F, 1.0F}},
        {Device::VertexFormat::Float2, {std::bit_cast<std::uint32_t>(2.5F), std::bit_cast<std::uint32_t>(-3.0F)}, {2.5F, -3.0F, 0.0F, 1.0F}},
        {Device::VertexFormat::Float3, {std::bit_cast<std::uint32_t>(2.5F), std::bit_cast<std::uint32_t>(-3.0F), std::bit_cast<std::uint32_t>(0.25F)}, {2.5F, -3.0F, 0.25F, 1.0F}},
        {Device::VertexFormat::Float4, {std::bit_cast<std::uint32_t>(2.5F), std::bit_cast<std::uint32_t>(-3.0F), std::bit_cast<std::uint32_t>(0.25F), std::bit_cast<std::uint32_t>(7.0F)}, {2.5F, -3.0F, 0.25F, 7.0F}},
        {Device::VertexFormat::Half2, {0xC0003800U}, {0.5F, -2.0F, 0.0F, 1.0F}},
        {Device::VertexFormat::Half4, {0xC0003800U, 0x34003C00U}, {0.5F, -2.0F, 1.0F, 0.25F}},
        {Device::VertexFormat::UByte4, {0xFF030201U}, {1.0F, 2.0F, 3.0F, 255.0F}, "checked_unsigned"},
        {Device::VertexFormat::UByte4Normalized, {0x33FF0066U}, {0.4F, 0.0F, 1.0F, 0.2F}},
        {Device::VertexFormat::Byte4Normalized, {0x00C0817FU}, {1.0F, -1.0F, -64.0F / 127.0F, 0.0F}},
        {Device::VertexFormat::Short2, {0xFFFE012CU}, {300.0F, -2.0F, 0.0F, 1.0F}, "checked_signed"},
        {Device::VertexFormat::Short2Normalized, {0x80017FFFU}, {1.0F, -1.0F, 0.0F, 1.0F}},
        {Device::VertexFormat::UShort2Normalized, {0x3333FFFFU}, {1.0F, 0.2F, 0.0F, 1.0F}},
        {Device::VertexFormat::Short4Normalized, {0x80017FFFU, 0x00004000U}, {1.0F, -1.0F, 16384.0F / 32767.0F, 0.0F}},
        {Device::VertexFormat::UShort4, {0x0001FFFFU, 0x012C0000U}, {65535.0F, 1.0F, 0.0F, 300.0F}, "checked_unsigned"},
        {Device::VertexFormat::UShort4Normalized, {0x3333FFFFU, 0x66660000U}, {1.0F, 0.2F, 0.0F, 0.4F}},
        {Device::VertexFormat::UInt, {70000U}, {70000.0F, 0.0F, 0.0F, 1.0F}, "checked_unsigned"},
        {Device::VertexFormat::UInt1010102Normalized, {0x400FFC00U | 341U}, {341.0F / 1023.0F, 1.0F, 0.0F, 1.0F / 3.0F}},
    }};
    static constexpr std::array<std::array<float, 2>, 3> kCover{{{-1.0F, -1.0F}, {3.0F, -1.0F}, {-1.0F, 3.0F}}};
    const std::array<Device::ColorTarget, 1> colors{};
    const Device::Buffer corners = device().makeBuffer({.data = std::as_bytes(std::span(kCover)), .usage = {.vertex = true}, .label = "haylen-test-cover"});
    for (const Case& test : kCases) {
        SCOPED_TRACE(static_cast<int>(test.format));
        const int size = Device::getSize(test.format);
        const std::array<Device::VertexBufferLayout, 2> buffers{{{.stride = 8}, {.stride = size, .perInstance = true}}};
        const std::array<Device::VertexAttribute, 2> attributes{{{.location = attribute(test.program, "position"), .format = Device::VertexFormat::Float2}, {.location = attribute(test.program, "value"), .buffer = 1, .format = test.format}}};
        const Device::Pipeline pipeline = device().makePipeline({.program = program(test.program), .buffers = buffers, .attributes = attributes, .colors = colors, .label = "haylen-test-format"});
        const Device::Buffer values = device().makeBuffer({.data = std::as_bytes(std::span(test.words)).first(static_cast<std::size_t>(size)), .usage = {.vertex = true}, .label = "haylen-test-value"});

        beginPass();
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = corners;
        bindings.vertexBuffers[1] = values;
        device().applyBindings(bindings);
        const std::array<std::array<float, 4>, 2> params{test.expected, {0.002F, 0.002F, 0.002F, 0.002F}};
        device().applyUniforms(0, std::as_bytes(std::span(params)));
        device().draw(0, 3, 1);
        EXPECT_TRUE(isNear(finish().at(4, 4), {0.0F, 1.0F, 0.0F, 1.0F}));
        device().destroy(values);
        device().destroy(pipeline);
    }

    device().destroy(corners);
}

// A dynamic buffer takes new contents every frame, which the draws of that frame read.
TEST_P(GpuDrawTest, ReadsTheContentsOfDynamicBuffersOfEachFrame) {
    const Device::Pipeline pipeline = makeColorPipeline("color");
    const Device::Buffer vertices = makeVertices(kSquare, Device::BufferUpdate::Stream);
    for (const math::Color color : {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}, math::Color{0.0F, 1.0F, 1.0F, 1.0F}}) {
        std::array<Vertex, 6> square = kSquare;
        for (Vertex& vertex : square) {
            vertex.color = color;
        }

        device().writeBuffer(vertices, 0, std::as_bytes(std::span(square)));
        beginPass();
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = vertices;
        device().applyBindings(bindings);
        applyColorParams({});
        device().draw(0, 6, 1);
        EXPECT_TRUE(isNear(finish().at(4, 4), color)) << color.toHex();
    }

    device().destroy(vertices);
    device().destroy(pipeline);
}

// The stages read their storage buffers whole: the vertex stage places each instance by the record of its index after the scale that every instance shares, the fragment stage colors it by its own record, and a dynamic storage buffer reads what its last write left.
TEST_P(GpuDrawTest, ReadsStorageBuffersInBothStages) {
    if (!capabilities().hasStorageBuffers()) {
        GTEST_SKIP() << "The device reads no storage buffers, as OpenGL ES 3.0 and WebGL2 do.";
    }

    EXPECT_GE(capabilities().maxVertexStorageBuffers, Device::kMinStorageBuffers);
    EXPECT_GE(capabilities().maxFragmentStorageBuffers, Device::kMinStorageBuffers);
    const std::vector<Device::VertexBufferLayout> buffers{{.stride = sizeof(Vertex)}};
    const std::vector<Device::VertexAttribute> attributes{{.location = attribute("stored", "position"), .format = Device::VertexFormat::Float3}};
    const std::array<Device::ColorTarget, 1> colors{};
    const Device::Pipeline pipeline = device().makePipeline({.program = program("stored"), .buffers = buffers, .attributes = attributes, .colors = colors, .label = "haylen-test-stored"});
    const Device::Buffer vertices = makeVertices(kSquare);

    // The square shrinks to a quarter of the target, and the two instances move it into the bottom-left and the top-right corners.
    const std::array<std::array<float, 4>, 3> offsets{{{0.25F, 0.25F, 0.0F, 0.0F}, {-0.75F, -0.75F, 0.0F, 0.0F}, {0.75F, 0.75F, 0.0F, 0.0F}}};
    const std::array<math::Color, 2> first{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}}};
    const std::array<math::Color, 2> second{{{0.0F, 1.0F, 0.0F, 1.0F}, {1.0F, 1.0F, 0.0F, 1.0F}}};
    const Device::Buffer placed = device().makeBuffer({.data = std::as_bytes(std::span(offsets)), .usage = {.storage = true}, .label = "haylen-test-offsets"});
    const Device::Buffer colored = device().makeBuffer({.size = sizeof(first), .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-colors"});
    for (const std::span<const math::Color> instances : {std::span(first), std::span(second)}) {
        device().writeBuffer(colored, 0, std::as_bytes(instances));
        beginPass();
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.vertexBuffers[0] = vertices;
        bindings.storageBuffers[0] = placed;
        bindings.storageBuffers[1] = colored;
        device().applyBindings(bindings);
        device().draw(0, 6, 2);
        const Pixels pixels = finish();

        EXPECT_TRUE(isNear(pixels.at(0, 7), instances[0]));
        EXPECT_TRUE(isNear(pixels.at(7, 0), instances[1]));
        EXPECT_TRUE(isNear(pixels.at(7, 7), math::Color::black()));
        EXPECT_TRUE(isNear(pixels.at(0, 0), math::Color::black()));
    }

    device().destroy(placed);
    device().destroy(colored);
    device().destroy(vertices);
    device().destroy(pipeline);
}

// The variants of a program that differ only in constants share one code, which the device specializes with the constants of each variant, the green in the vertex stage and the red in the fragment stage, so each variant draws its own color.
TEST_P(GpuDrawTest, SpecializesTheConstantsOfEachVariant) {
    const std::array<std::pair<std::string_view, math::Color>, 4> variants{{
        {"specialized", {0.0F, 0.0F, 1.0F, 1.0F}},
        {"specialized_green", {0.0F, 1.0F, 1.0F, 1.0F}},
        {"specialized_red", {1.0F, 0.0F, 0.0F, 1.0F}},
        {"specialized_green_red", {1.0F, 1.0F, 0.0F, 1.0F}},
    }};
    const std::array<Device::ColorTarget, 1> colors{};
    for (const auto& [name, color] : variants) {
        const Device::Pipeline pipeline = device().makePipeline({.program = program(name), .colors = colors, .label = "haylen-test-specialized"});
        beginPass();
        device().applyPipeline(pipeline);
        device().applyBindings({});
        device().draw(0, 3, 1);
        const Pixels pixels = finish();

        EXPECT_TRUE(isNear(pixels.at(4, 4), color)) << "The variant \"" << name << "\" drew another color.";
        device().destroy(pipeline);
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuDrawTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuDrawTest);

} // namespace haylen::gpu
