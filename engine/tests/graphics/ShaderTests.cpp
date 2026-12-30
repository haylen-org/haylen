#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/NullDevice.hpp"
#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderPackageWriter.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/PackageReader.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/ShaderPackages.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::graphics {

class ShaderTest : public ::testing::Test {
  protected:
    using Problem = graphics::ShaderPackageError::Problem;
    using Contents = graphics::ShaderPackageWriter::Contents;

    // The most allocations that opening a package makes for each of its reflections, interfaces and programs, for the lists of the index and the checked reflections and interfaces of the resource, since no name is copied.
    static constexpr std::size_t kAllocationsPerItem = 12;

    // Reads the bytes of a package and returns the rule of the package that they break, or nothing when they read. Every refusal names the file and the command that compiles it again.
    [[nodiscard]] static std::optional<Problem> readError(std::span<const std::uint8_t> bytes) {
        try {
            static_cast<void>(graphics::Shader::parse(bytes, "shaders/small.shader"));
        } catch (const graphics::ShaderPackageError& error) {
            EXPECT_STREQ(error.what(), "The shader file \"shaders/small.shader\" is damaged or was made by another version of the Haylen shader compiler. Run the app with \"haylen app run\", which compiles its shaders again.");
            return error.getProblem();
        }

        return std::nullopt;
    }

    // Checks that every program of a package holds the code and the libraries that it holds in the package it came from.
    static void expectSameCode(const graphics::ShaderPackage& package, const graphics::ShaderPackage& full) {
        for (const graphics::ShaderPackage::Program& program : package.getPrograms()) {
            const auto original = std::ranges::find(full.getPrograms(), program.name, &graphics::ShaderPackage::Program::name);
            ASSERT_NE(original, full.getPrograms().end());
            for (const graphics::ShaderPackage::Code& code : program.codes) {
                const auto from = std::ranges::find(original->codes, code.target, &graphics::ShaderPackage::Code::target);
                ASSERT_NE(from, original->codes.end());
                std::vector<std::pair<std::size_t, std::size_t>> stages{{code.vertex, from->vertex}, {code.fragment, from->fragment}};
                if (program.kind == graphics::ShaderPackage::kComputeKind) {
                    stages = {{code.compute, from->compute}};
                }

                for (const auto& [source, place] : stages) {
                    EXPECT_TRUE(std::ranges::equal(package.getSource(source).code, full.getSource(place).code)) << program.name;
                    EXPECT_TRUE(std::ranges::equal(package.getSource(source).library, full.getSource(place).library)) << program.name;
                }
            }
        }
    }

    // A file of which the device lacks some ranges, whose reads fail, and whose other bytes past the index are still on their way while `waits` is set. It counts the ranges that a load asked for.
    class DeliveredReader final : public io::PackageReader {
      public:
        DeliveredReader(std::span<const std::uint8_t> content, std::vector<graphics::ShaderPackage::Range> lacking) : bytes(content), absent(std::move(lacking)) {}

        [[nodiscard]] std::uint64_t getSize() const noexcept override {
            return bytes.size();
        }
        [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override {
            if (std::ranges::any_of(absent, [&](const graphics::ShaderPackage::Range& range) { return offset < range.offset + range.size && range.offset < offset + target.size(); })) {
                throw std::runtime_error("The device lacks these bytes.");
            }

            if (waits && asked > 0) {
                throw Waiting("The bytes are on their way.", offset);
            }

            const std::size_t count = std::min<std::size_t>(target.size(), bytes.size() - static_cast<std::size_t>(offset));
            std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(offset), count, target.begin());
            return count;
        }
        [[nodiscard]] bool isRangeWaiting(std::uint64_t, std::uint64_t) noexcept override {
            ++asked;
            return waits;
        }

        bool waits = false;
        std::size_t asked = 0;

      private:
        std::span<const std::uint8_t> bytes;
        std::vector<graphics::ShaderPackage::Range> absent;
    };

    // Writes the small shader with a change and returns the rule that the package breaks, or nothing when it reads.
    template <typename Change> [[nodiscard]] static std::optional<Problem> changeError(Change change) {
        Contents contents = test::ShaderPackages::small();
        change(contents);
        return readError(test::ShaderPackages::write(contents));
    }

    // Bytes that do not compress, so a package whose code they are is as large as its code.
    [[nodiscard]] static std::vector<std::byte> makeNoise(std::size_t size) {
        std::vector<std::byte> noise(size);
        std::uint32_t state = 1;
        for (std::byte& value : noise) {
            state = state * 1664525U + 1013904223U;
            value = static_cast<std::byte>(state >> 24U);
        }
        return noise;
    }

    // A package whose program holds the code of a port, which no shader of the engine holds.
    [[nodiscard]] static std::vector<std::uint8_t> writeLargePackage(std::vector<std::byte> code) {
        const std::vector<graphics::ShaderPackage::Binding> bindings{{.slot = 1, .set = 0, .binding = 1}, {.slot = 1, .set = 0, .binding = 2}, {.slot = 1, .set = 0, .binding = 3}};
        return test::ShaderPackages::write(test::ShaderPackages::withTarget(test::ShaderPackages::kPort, std::move(code), bindings));
    }

    [[nodiscard]] static graphics::ShaderPackage::Program& sprite(Contents& contents) {
        return contents.programs.front();
    }

    // A package of many programs with code for the device of a port, which no shader of the engine holds, so the preparations that the null device counts are those of the package alone.
    [[nodiscard]] static std::string writePortPrograms(int count) {
        const std::vector<graphics::ShaderPackage::Binding> bindings{{.slot = 1, .set = 0, .binding = 1}, {.slot = 1, .set = 0, .binding = 2}, {.slot = 1, .set = 0, .binding = 3}};
        Contents contents = test::ShaderPackages::withTarget(test::ShaderPackages::kPort, test::ShaderPackages::bytes("PORT"), bindings);
        const graphics::ShaderPackage::Program first = contents.programs.front();
        for (int copy = 1; copy < count; ++copy) {
            graphics::ShaderPackage::Program program = first;
            program.name = contents.names.emplace_back(std::format("sprite_{}", copy));
            program.program = program.name;
            contents.programs.push_back(std::move(program));
        }

        const std::vector<std::uint8_t> bytes = test::ShaderPackages::write(contents);
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] static test::EngineFixture::Options deviceOf(gpu::Language language) {
        // clang-format off
        return {.gpuDevice = [language] {
            return std::make_unique<gpu::NullDevice>(language);
        }};
        // clang-format on
    }

    [[nodiscard]] static test::EngineFixture::Options portDevice() {
        // clang-format off
        return {.gpuDevice = [] {
            return std::make_unique<gpu::NullDevice>(gpu::Language::Port, gpu::NullDevice::getDefaultCapabilities(), gpu::Api::Port);
        }};
        // clang-format on
    }

    [[nodiscard]] static const gpu::NullDevice& getGpu(test::EngineFixture& fixture) {
        return dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
    }

    [[nodiscard]] static graphics::ShaderPackage::Layout& layout(Contents& contents) {
        return contents.layouts.front();
    }

    // Gives the small shader a storage buffer of the vertex stage, which each of its two languages binds.
    static void addStorage(Contents& contents) {
        layout(contents).storageBuffers.push_back({.name = "haylen_records", .stage = 0, .slot = 2, .size = 16, .stride = 16});
        contents.interfaces[0].storageBuffers.push_back({.slot = 2, .set = 0, .binding = 0});
        contents.interfaces[1].storageBuffers.push_back({.slot = 2, .set = 0, .binding = 2});
    }

    // Writes the small shader with a storage buffer and a change and returns the rule that the package breaks, or nothing when it reads.
    template <typename Change> [[nodiscard]] static std::optional<Problem> storageError(Change change) {
        Contents contents = test::ShaderPackages::small();
        addStorage(contents);
        change(contents);
        return readError(test::ShaderPackages::write(contents));
    }

    // What OpenGL ES 3.0 and WebGL2 guarantee every device: uniform blocks per stage and their size in bytes, texture units per stage and in all, and vertex attributes.
    static constexpr std::size_t kGuaranteedBlocks = 12;
    static constexpr std::uint32_t kGuaranteedBlockSize = 16384;
    static constexpr std::size_t kGuaranteedStageTextures = 16;
    static constexpr std::size_t kGuaranteedTextures = 32;
    static constexpr std::size_t kGuaranteedAttributes = 16;
    static constexpr std::array<std::string_view, 3> kStageNames{"vertex", "fragment", "compute"};

    // The packages whose compute programs bind more storage buffers than `Device::kMinStorageBuffers`, with how many, which the engine runs only on a device that reads as many.
    static constexpr std::array<std::pair<std::string_view, std::size_t>, 9> kComputeStorages{{{"cloth3d", 5}, {"culling3d", 5}, {"fluid3d", 5}, {"lightmapbake3d", gpu::Device::kMaxStorageBuffers}, {"lightprobes3d", gpu::Device::kMaxStorageBuffers}, {"metaballs3d", 6}, {"particles3d", 5}, {"pathtrace3d", gpu::Device::kMaxStorageBuffers}, {"voxels3d", 6}}};

    // The first promise of every device that runs compute programs or reads storage buffers that a reflection passes, or an empty text when it fits them all: the storage buffers of each stage and, as WebGPU guarantees them, its textures and samplers.
    [[nodiscard]] static std::string findPassedStoragePromise(std::string_view package, const graphics::ShaderPackage::Layout& reflection) {
        const auto asked = std::ranges::find(kComputeStorages, package, &std::pair<std::string_view, std::size_t>::first);
        constexpr std::size_t kLeast = gpu::Device::kMinStorageBuffers;
        const std::array<std::size_t, 3> most{kLeast, kLeast, asked != kComputeStorages.end() ? asked->second : kLeast};
        for (std::uint8_t stage = 0; stage < kStageNames.size(); ++stage) {
            const auto buffers = static_cast<std::size_t>(std::ranges::count(reflection.storageBuffers, stage, &graphics::ShaderPackage::StorageBuffer::stage));
            const auto textures = static_cast<std::size_t>(std::ranges::count(reflection.textures, stage, &graphics::ShaderPackage::Texture::stage));
            const auto samplers = static_cast<std::size_t>(std::ranges::count(reflection.samplers, stage, &graphics::ShaderPackage::Sampler::stage));
            if (buffers > most.at(stage)) {
                return std::format("its {} stage binds {} storage buffers, past {}", kStageNames.at(stage), buffers, most.at(stage));
            }
            if (textures > kGuaranteedStageTextures || samplers > kGuaranteedStageTextures) {
                return std::format("its {} stage binds {} textures and {} samplers, past {} of each", kStageNames.at(stage), textures, samplers, kGuaranteedStageTextures);
            }
        }
        return {};
    }

    // The first guarantee of OpenGL ES 3.0 and WebGL2 that a reflection passes, or an empty text when it fits them all.
    [[nodiscard]] static std::string findPassedGuarantee(const graphics::ShaderPackage::Layout& reflection) {
        std::array<std::size_t, 2> blocks{};
        std::array<std::size_t, 2> textures{};
        for (const graphics::ShaderPackage::Block& block : reflection.blocks) {
            for (std::size_t stage = 0; stage < blocks.size(); ++stage) {
                blocks.at(stage) += (block.stages >> stage) & 1U;
            }
            if (block.size > kGuaranteedBlockSize) {
                return std::format("its uniform block \"{}\" holds {} bytes, past {}", block.name, block.size, kGuaranteedBlockSize);
            }
        }

        for (const graphics::ShaderPackage::Pair& pair : reflection.pairs) {
            ++textures.at(pair.stage);
        }

        for (std::size_t stage = 0; stage < blocks.size(); ++stage) {
            if (blocks[stage] > kGuaranteedBlocks) {
                return std::format("its {} stage reads {} uniform blocks, past {}", kStageNames[stage], blocks[stage], kGuaranteedBlocks);
            }
            if (textures[stage] > kGuaranteedStageTextures) {
                return std::format("its {} stage reads {} textures, past {}", kStageNames[stage], textures[stage], kGuaranteedStageTextures);
            }
        }

        if (textures[0] + textures[1] > kGuaranteedTextures) {
            return std::format("its stages read {} textures, past {}", textures[0] + textures[1], kGuaranteedTextures);
        }
        if (reflection.attributes.size() > kGuaranteedAttributes) {
            return std::format("it takes {} vertex attributes, past {}", reflection.attributes.size(), kGuaranteedAttributes);
        }
        return {};
    }

    // The bindings of the small shader in SPIR-V.
    [[nodiscard]] static std::vector<graphics::ShaderPackage::Binding> getSpirvBindings() {
        return {{.slot = 1, .set = 0, .binding = 1}, {.slot = 1, .set = 1, .binding = 1}, {.slot = 1, .set = 1, .binding = 65}};
    }

    // The small shader in SPIR-V of the given bytes with the variants "sprite_fog_tint" and "sprite_tint_glow", whose features "tint" and "glow" are constants.
    [[nodiscard]] static Contents withConstants(std::size_t bytes) {
        Contents contents = test::ShaderPackages::withTarget(test::ShaderPackages::kSpirv, std::vector<std::byte>(bytes), getSpirvBindings());
        contents.features = {{.name = "fog", .defines = {"HAYLEN_FOG"}}, {.name = "tint", .constant = "HAYLEN_TINT"}, {.name = "glow", .constant = "HAYLEN_GLOW"}};
        for (const auto& [name, key] : std::array<std::pair<std::string_view, std::uint64_t>, 2>{{{"sprite_fog_tint", 0b011}, {"sprite_tint_glow", 0b110}}}) {
            graphics::ShaderPackage::Program variant = contents.programs[0];
            variant.name = contents.names.emplace_back(name);
            variant.key = key;
            contents.programs.push_back(std::move(variant));
        }

        return contents;
    }

    // The small shader whose texture and sampler belong to the shader library, with the name and the type of the texture as a version of the library gives them.
    [[nodiscard]] static graphics::Shader withLibraryTexture(std::string_view name, std::uint8_t type) {
        Contents contents = test::ShaderPackages::small();
        contents.layouts[0].textures[0].name = name;
        contents.layouts[0].textures[0].type = type;
        contents.layouts[0].samplers[0].name = "haylen_table_sampler";
        return graphics::Shader::parse(test::ShaderPackages::write(contents));
    }
};

TEST_F(ShaderTest, CompilesWithAppShadersIntoEveryProgramWithItsReflection) {
    const graphics::Shader shader = graphics::Shader::parse(test::MaterialShaders::tint());
    EXPECT_EQ(shader.getName(), "tint");
    EXPECT_EQ(shader.getVersion(), 1U);

    EXPECT_EQ(shader.getSourcePrograms(), std::vector<std::string>{"tint"});
    for (std::size_t variant = 0; variant < graphics2d::Material2D::kVariants.size(); ++variant) {
        EXPECT_TRUE(shader.findVariant("tint", graphics2d::Material2D::getFeatures(variant)).has_value()) << variant;
    }

    EXPECT_TRUE(shader.hasProgram("tint_batch_lit"));
    EXPECT_EQ(shader.getProgramFeatures("tint_batch_lit"), (std::vector<std::string_view>{"batch", "lit"}));
    constexpr std::array<std::string_view, 2> kSwapped{"lit", "batch"};
    EXPECT_EQ(shader.findVariant("tint", kSwapped), "tint_batch_lit");
    constexpr std::array<std::string_view, 1> kLit{"lit"};
    EXPECT_NE(shader.findVariant("tint", kLit), "tint_batch_lit");

    EXPECT_FALSE(shader.hasProgram("light"));

    // The blocks of the material keep the std140 layout the shader compiler gives them, and the blocks and texture of the shader library stay out.
    ASSERT_EQ(shader.getBlocks().size(), 3U);
    EXPECT_EQ(shader.getBlocks()[0].name, "tint_params");
    EXPECT_EQ(shader.getBlocks()[0].slot, 1);
    EXPECT_EQ(shader.getBlocks()[0].size, 144U);
    EXPECT_EQ(shader.getBlocks()[1].name, "tint_extra");
    EXPECT_EQ(shader.getBlocks()[1].slot, 2);
    EXPECT_EQ(shader.getBlocks()[1].size, 64U);
    EXPECT_EQ(shader.getBlocks()[2].name, "tint_counts");
    EXPECT_EQ(shader.getBlocks()[2].size, 16U);

    using Type = graphics::Shader::UniformType;
    const std::vector<std::string_view> names{"tint", "strength", "offset", "steps", "transform", "palette", "glow", "weights"};
    const std::vector<Type> types{Type::Vec4, Type::Float, Type::Vec2, Type::Int, Type::Mat4, Type::Vec4, Type::Vec3, Type::Float};
    const std::vector<std::uint32_t> offsets{0, 16, 24, 0, 32, 96, 0, 16};
    ASSERT_EQ(shader.getUniforms().size(), names.size());

    for (std::size_t index = 0; index < names.size(); ++index) {
        const graphics::Shader::Uniform* uniform = shader.findUniform(names[index]);
        ASSERT_NE(uniform, nullptr) << names[index];
        EXPECT_EQ(uniform->type, types[index]) << names[index];
        EXPECT_EQ(uniform->offset, offsets[index]) << names[index];
    }

    const graphics::Shader::Uniform* palette = shader.findUniform("palette");
    const graphics::Shader::Uniform* weights = shader.findUniform("weights");
    const graphics::Shader::Uniform* glow = shader.findUniform("glow");
    const graphics::Shader::Uniform* steps = shader.findUniform("steps");
    ASSERT_NE(palette, nullptr);
    ASSERT_NE(weights, nullptr);
    ASSERT_NE(glow, nullptr);
    ASSERT_NE(steps, nullptr);
    EXPECT_EQ(palette->count, 3);
    EXPECT_EQ(weights->count, 3);
    EXPECT_EQ(glow->block, 1U);
    EXPECT_EQ(steps->block, 2U);
    EXPECT_EQ(shader.findUniform("sprite_texture"), nullptr);

    ASSERT_EQ(shader.getTextures().size(), 1U);
    const graphics::Shader::TextureSlot* mask = shader.findTexture("mask_texture");
    ASSERT_NE(mask, nullptr);
    EXPECT_EQ(mask->slot, 1);
    EXPECT_EQ(shader.findTexture("sprite_texture"), nullptr);

    // The properties describe the uniforms and the texture of the source as its tags give them, for inspectors.
    ASSERT_EQ(shader.getProperties().size(), 4U);
    const graphics::Shader::Property* tint = shader.findProperty("tint");
    const graphics::Shader::Property* strength = shader.findProperty("strength");
    const graphics::Shader::Property* stepsProperty = shader.findProperty("steps");
    const graphics::Shader::Property* maskProperty = shader.findProperty("mask_texture");
    ASSERT_NE(tint, nullptr);
    ASSERT_NE(strength, nullptr);
    ASSERT_NE(stepsProperty, nullptr);
    ASSERT_NE(maskProperty, nullptr);
    EXPECT_TRUE(tint->color);
    EXPECT_EQ(tint->group, "Tint look");
    EXPECT_FALSE(tint->range.has_value());
    ASSERT_TRUE(strength->range.has_value());
    EXPECT_FLOAT_EQ(strength->range->min, 0.0F);
    EXPECT_FLOAT_EQ(strength->range->max, 2.5F);
    EXPECT_EQ(strength->unit, "x");
    EXPECT_FALSE(strength->color);
    EXPECT_EQ(stepsProperty->options, (std::vector<std::string>{"one", "two", "three"}));
    EXPECT_EQ(maskProperty->group, "Masks");
    EXPECT_EQ(shader.findProperty("offset"), nullptr);

    EXPECT_EQ(graphics::Shader::getComponentCount(Type::Mat4), 16);
    EXPECT_EQ(graphics::Shader::getArrayStride(Type::Float), 16U);
    EXPECT_EQ(graphics::Shader::getArrayStride(Type::Vec3), 16U);
    EXPECT_EQ(graphics::Shader::getArrayStride(Type::Mat4), 64U);
}

// A program shares the library of other shaders when one of them declares every binding of the library that it declares with the same name, slot, size and type, so a binding that another version of the library names or types otherwise tells them apart, while the bindings of the shader itself never count.
TEST_F(ShaderTest, TellsAProgramCompiledWithAnotherVersionOfTheLibrary) {
    const std::array<graphics::Shader, 2> library{graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small())), withLibraryTexture("haylen_table", 0)};
    const graphics::Shader own = library[0];
    const graphics::Shader renamed = withLibraryTexture("haylen_old_table", 0);
    const graphics::Shader layered = withLibraryTexture("haylen_table", 1);

    test::EngineFixture fixture({}, nullptr, deviceOf(gpu::Language::MetalMacos));
    graphics::Device& device = fixture.engine().getGraphics();

    EXPECT_TRUE(library[1].sharesLibraryWith(device, "sprite", library));
    EXPECT_TRUE(own.sharesLibraryWith(device, "sprite", std::span(library).first(1)));
    EXPECT_FALSE(library[1].sharesLibraryWith(device, "sprite", std::span(library).first(1)));
    EXPECT_FALSE(renamed.sharesLibraryWith(device, "sprite", library));
    EXPECT_FALSE(layered.sharesLibraryWith(device, "sprite", library));
    EXPECT_THROW(static_cast<void>(own.sharesLibraryWith(device, "missing", library)), std::invalid_argument);
}

// Only the code that the device runs counts, so the code for a device without storage buffers, whose library binds a data image instead, shares the library of the shaders of a build that carry no such device, while that code alone is told apart on such a device.
TEST_F(ShaderTest, ComparesTheLibraryOfTheCodeThatTheDeviceRuns) {
    const std::array<graphics::Shader, 1> library{withLibraryTexture("haylen_table", 0)};
    Contents contents = test::ShaderPackages::small();
    layout(contents).textures[0].name = "haylen_table";
    layout(contents).samplers[0].name = "haylen_table_sampler";
    graphics::ShaderPackage::Layout imageLayout = layout(contents);
    imageLayout.textures[0].name = "haylen_lights_image";
    contents.layouts.push_back(std::move(imageLayout));
    contents.targets[1] = test::ShaderPackages::kGlsl300es;
    contents.sources[1].target = test::ShaderPackages::kGlsl300es;
    sprite(contents).codes[1].target = test::ShaderPackages::kGlsl300es;
    sprite(contents).codes[1].layout = 1;
    const graphics::Shader tiers = graphics::Shader::parse(test::ShaderPackages::write(contents));

    for (const auto [language, shares] : {std::pair{gpu::Language::MetalMacos, true}, std::pair{gpu::Language::Glsl300es, false}}) {
        test::EngineFixture fixture({}, nullptr, deviceOf(language));
        EXPECT_EQ(tiers.sharesLibraryWith(fixture.engine().getGraphics(), "sprite", library), shares) << static_cast<int>(language);
    }
}

// The reader refuses bytes that are no package of this version, and every count, offset and size that points past the bytes it holds, before it allocates for it.
TEST_F(ShaderTest, RejectsBytesThatAreNotShaderPackages) {
    const std::vector<std::uint8_t> valid = test::ShaderPackages::write(test::ShaderPackages::small());
    EXPECT_EQ(readError(valid), std::nullopt);
    EXPECT_EQ(readError(test::TestFiles::bytes("not a package")), Problem::Structure);
    EXPECT_EQ(readError(std::span(valid).first(19)), Problem::Structure);

    std::vector<std::uint8_t> version = valid;
    version[8] = 5;
    EXPECT_EQ(readError(version), Problem::Version);

    // A compressed index that ends early, a declared size of the index that differs from its frame and one past the limit of the reader.
    EXPECT_EQ(readError(std::span(valid).first(30)), Problem::Structure);
    std::vector<std::uint8_t> length = valid;
    length[16] ^= 1U;
    EXPECT_EQ(readError(length), Problem::Code);
    std::vector<std::uint8_t> huge = valid;
    huge[19] = 0x7F;
    EXPECT_EQ(readError(huge), Problem::Code);

    // Every chunk lies inside the file and decodes to the size it declares, and every program names a reflection of the file.
    EXPECT_EQ(readError(std::span(valid).first(valid.size() - 1)), Problem::Code);

    // The dictionary of the first chunk follows the name of the package, the counts of its features and properties, the features its variants take, the mark of the list of a graph, its targets, the count of its dictionaries and chunks and the place of the chunk, and names a dictionary that the package holds or none.
    std::vector<std::uint8_t> index = test::ShaderPackages::index(valid);
    const std::size_t dictionary = 2 + test::ShaderPackages::small().name.size() + 1 + 2 + 8 + 1 + 3 + 1 + 4 + 12;
    ASSERT_EQ(index.at(dictionary), 0U);
    index[dictionary] = 1;
    EXPECT_EQ(readError(test::ShaderPackages::withIndex(valid, index)), Problem::Code);

    Contents unnamed = test::ShaderPackages::small();
    sprite(unnamed).codes[0].layout = 1;
    EXPECT_THROW(static_cast<void>(test::ShaderPackages::write(unnamed)), std::invalid_argument);

    const graphics::Shader empty;
    EXPECT_FALSE(empty.isValid());
    EXPECT_THROW(static_cast<void>(empty.getName()), std::logic_error);
    graphics::Shader target;
    EXPECT_THROW(target.replace(graphics::Shader::parse(test::MaterialShaders::tint())), std::logic_error);
}

// The reflections of a package share their parts, so a second one that differs from the first only in its outputs adds the row of its numbers alone to the index, and both read with every part.
TEST_F(ShaderTest, StoresEachPartThatTheReflectionsShareOnce) {
    constexpr std::size_t kReflectionSize = 43;
    Contents contents = test::ShaderPackages::small();
    addStorage(contents);
    const std::size_t alone = test::ShaderPackages::index(test::ShaderPackages::write(contents)).size();
    contents.layouts.push_back(layout(contents));
    contents.layouts[1].outputs = 2;
    sprite(contents).codes[1].layout = 1;
    const std::vector<std::uint8_t> written = test::ShaderPackages::write(contents);
    EXPECT_EQ(test::ShaderPackages::index(written).size(), alone + kReflectionSize);

    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(written);
    EXPECT_EQ(package->getParts().blocks.size(), 1U);
    EXPECT_EQ(package->getParts().storageBuffers.size(), 1U);
    for (std::size_t reflection = 0; reflection < 2; ++reflection) {
        const graphics::ShaderPackage::Layout read = package->getLayout(reflection);
        ASSERT_EQ(read.blocks.size(), 1U) << reflection;
        EXPECT_EQ(read.blocks[0].members[0].name, "tint") << reflection;
        ASSERT_EQ(read.storageBuffers.size(), 1U) << reflection;
        EXPECT_EQ(read.attributes.size(), 1U) << reflection;
        EXPECT_EQ(read.outputs, static_cast<int>(reflection) + 1);
    }
}

// The tables of the parts are hostile like every byte of a package: a count past the bytes that are left and a number past the entries of its table are refused before the reader uses them, and no other word of the index reaches past what it holds.
TEST_F(ShaderTest, RefusesTablesWhoseCountsAndNumbersPointPastThem) {
    const std::vector<std::uint8_t> valid = test::ShaderPackages::write(test::ShaderPackages::small());
    const std::vector<std::uint8_t> index = test::ShaderPackages::index(valid);
    // clang-format off
    const auto changeWord = [&valid, &index](std::size_t offset, std::uint8_t value) {
        std::vector<std::uint8_t> changed = index;
        std::fill_n(changed.begin() + static_cast<std::ptrdiff_t>(offset), 4, std::uint8_t{0});
        changed[offset] = value;
        return readError(test::ShaderPackages::withIndex(valid, changed));
    };
    // clang-format on

    // The reflection names the first list of each of its nine kinds, then its one output and no workgroup, after the count of the reflections.
    std::vector<std::uint8_t> row{1, 0, 0, 0};
    constexpr std::size_t kLists = 9;
    row.resize(4 + kLists * 4);
    row.insert(row.end(), {1, 0, 0, 0, 0, 0, 0});
    const auto reflection = std::ranges::search(index, row);
    ASSERT_FALSE(reflection.empty());
    const auto first = static_cast<std::size_t>(reflection.begin() - index.begin()) + 4;
    for (std::size_t list = 0; list < kLists; ++list) {
        EXPECT_EQ(changeWord(first + 4 * list, 0), std::nullopt) << list;
        EXPECT_EQ(changeWord(first + 4 * list, 1), Problem::Structure) << list;
    }

    // The one list of blocks holds the one block, and the one list of storage buffers after it is empty.
    const std::vector<std::uint8_t> lists{1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0};
    const auto blocks = std::ranges::search(index, lists);
    ASSERT_FALSE(blocks.empty());
    const auto block = static_cast<std::size_t>(blocks.begin() - index.begin()) + 5;
    EXPECT_EQ(changeWord(block, 0), std::nullopt);
    EXPECT_EQ(changeWord(block, 1), Problem::Structure);

    // Any word that holds the largest number is refused with the error of a damaged package or changes nothing that the reader relies on.
    for (std::size_t offset = 0; offset + 4 <= index.size(); ++offset) {
        std::vector<std::uint8_t> changed = index;
        std::fill_n(changed.begin() + static_cast<std::ptrdiff_t>(offset), 4, std::uint8_t{0xFF});
        EXPECT_NO_THROW(static_cast<void>(readError(test::ShaderPackages::withIndex(valid, changed)))) << offset;
    }

    for (std::size_t size = 0; size < index.size(); ++size) {
        const std::vector<std::uint8_t> cut(index.begin(), index.begin() + static_cast<std::ptrdiff_t>(size));
        EXPECT_TRUE(readError(test::ShaderPackages::withIndex(valid, cut)).has_value()) << size;
    }
}

TEST_F(ShaderTest, RejectsProgramsAndReflectionThatBreakTheGpuLimits) {
    // Every slot and source index stays inside the bind slots of every GPU device and the sources of the package of its target.
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).attributes[0].location = 16; }), Problem::SlotRange);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].slot = 8; }), Problem::SlotRange);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).textures[0].slot = 32; }), Problem::SlotRange);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).samplers[0].slot = 12; }), Problem::SlotRange);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).pairs[0].texture = 2; }), Problem::UnknownPair);
    EXPECT_EQ(changeError([](Contents& contents) { sprite(contents).codes[1].fragment = 0; }), Problem::MissingSource);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).outputs = 9; }), Problem::Outputs);
    EXPECT_FALSE(changeError([](Contents& contents) { layout(contents).outputs = 0; }).has_value());

    // Values outside the ones the shader compiler writes fail instead of taking a default.
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].stages = graphics::ShaderPackage::kComputeStageBit; }), Problem::Stage);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).textures[0].type = 6; }), Problem::TextureType);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).textures[0].sampleType = 5; }), Problem::SampleType);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).samplers[0].type = 3; }), Problem::SamplerType);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].members[0].type = "mat3"; }), Problem::UniformType);
    // clang-format off
    const auto withUnknownLanguage = [](Contents& contents) {
        contents.targets[1] = graphics::ShaderPackage::kTargetCount;
        contents.sources[1].target = graphics::ShaderPackage::kTargetCount;
        sprite(contents).codes[1].target = graphics::ShaderPackage::kTargetCount;
    };
    // clang-format on
    EXPECT_EQ(changeError(withUnknownLanguage), Problem::UnknownLanguage);
    EXPECT_EQ(changeError([](Contents& contents) { sprite(contents).key = 1; }), Problem::Structure);
    EXPECT_EQ(changeError([](Contents& contents) { contents.taken = 1; }), Problem::Structure);
    EXPECT_EQ(changeError([](Contents& contents) { contents.programs.push_back(contents.programs.front()); }), Problem::Structure);

    // Blocks hold whole vectors, OpenGL finds each block of the program by a name, and every other language binds every slot.
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].size = 24; }), Problem::BlockSize);
    EXPECT_EQ(changeError([](Contents& contents) { contents.interfaces[1].blockNames[0].second = {}; }), Problem::OpenGlBlock);
    EXPECT_EQ(changeError([](Contents& contents) { contents.interfaces[1].blockNames.emplace_back(2, "extra"); }), Problem::OpenGlBlock);
    EXPECT_EQ(changeError([](Contents& contents) { contents.interfaces[0].textures.clear(); }), Problem::MissingBinding);

    // A storage buffer holds whole words at a slot of the contract that no other takes, and every language of the package binds it.
    EXPECT_FALSE(storageError([](Contents&) {}).has_value());
    EXPECT_EQ(storageError([](Contents& contents) { layout(contents).storageBuffers[0].slot = 8; }), Problem::SlotRange);
    EXPECT_EQ(storageError([](Contents& contents) { layout(contents).storageBuffers[0].stride = 6; }), Problem::BlockSize);
    EXPECT_EQ(storageError([](Contents& contents) { layout(contents).storageBuffers[0] = {.name = "haylen_records", .stage = 0, .slot = 2}; }), Problem::BlockSize);
    EXPECT_EQ(storageError([](Contents& contents) { layout(contents).storageBuffers.push_back(layout(contents).storageBuffers[0]); }), Problem::SharedSlot);
    EXPECT_EQ(storageError([](Contents& contents) { contents.interfaces[0].storageBuffers.clear(); }), Problem::MissingBinding);
    // clang-format off
    const auto withoutStorage = [](Contents& contents) {
        contents.targets[1] = test::ShaderPackages::kGlsl300es;
        contents.sources[1].target = test::ShaderPackages::kGlsl300es;
        sprite(contents).codes[1].target = test::ShaderPackages::kGlsl300es;
    };
    // clang-format on
    EXPECT_EQ(storageError(withoutStorage), Problem::MissingBinding);

    // Materials write every uniform inside its block.
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].members[0].offset = 4; }), Problem::UniformLayout);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].members[0].count = 2; }), Problem::UniformLayout);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].members[0].count = 0; }), Problem::UniformLayout);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].members[0].offset = 4294967295; }), Problem::UniformLayout);
    EXPECT_EQ(changeError([](Contents& contents) { layout(contents).blocks[0].size = 4294967280; }), std::nullopt);
}

// A compute program holds the code of the targets that run it with its storage images and the size of its workgroups, which the package and a shader asset read, while a compute program whose reflection names a stage of a render program is refused.
TEST_F(ShaderTest, ReadsAndKeepsComputePrograms) {
    Contents contents = test::ShaderPackages::small();
    contents.layouts.push_back({
        .storageBuffers = {{.name = "counts", .stage = graphics::ShaderPackage::kComputeStage, .slot = 0, .size = 4, .stride = 4, .access = 2}},
        .images = {{.name = "target", .stage = graphics::ShaderPackage::kComputeStage, .slot = 1, .type = 0, .format = 3, .access = 1}},
        .workgroupSize = {8, 8, 1},
    });
    contents.interfaces.push_back({.compute = {.entry = "main"}, .storageBuffers = {{.slot = 0, .set = 0, .binding = 0}}, .images = {{.slot = 1, .set = 0, .binding = 1}}});
    graphics::ShaderPackage::Program fill{.name = "fill", .program = "fill", .kind = graphics::ShaderPackage::kComputeKind};
    fill.codes.push_back({.target = test::ShaderPackages::kGlsl430, .compute = 1, .layout = 1, .interfaceIndex = 2});
    contents.programs.push_back(std::move(fill));
    const std::vector<std::uint8_t> bytes = test::ShaderPackages::write(contents);

    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(bytes);
    ASSERT_EQ(package->getPrograms().size(), 2U);
    const graphics::ShaderPackage::Program& read = package->getPrograms()[1];
    EXPECT_EQ(read.kind, graphics::ShaderPackage::kComputeKind);
    ASSERT_EQ(read.codes.size(), 1U);
    EXPECT_EQ(read.codes[0].compute, 1U);
    EXPECT_EQ(package->getInterfaces()[read.codes[0].interfaceIndex].compute.entry, "main");
    const graphics::ShaderPackage::Layout reflection = package->getLayout(read.codes[0].layout);
    EXPECT_EQ(reflection.workgroupSize, (std::array<std::uint16_t, 3>{8, 8, 1}));
    ASSERT_EQ(reflection.images.size(), 1U);
    EXPECT_EQ(reflection.images[0].format, std::uint8_t{3});
    EXPECT_EQ(reflection.storageBuffers[0].access, std::uint8_t{2});

    const Contents kept = graphics::ShaderPackageWriter::keep(*package, [](const graphics::ShaderPackage::Program& program) { return program.name == "fill"; });
    ASSERT_EQ(kept.programs.size(), 1U);
    EXPECT_EQ(kept.sources.size(), 1U);
    EXPECT_EQ(kept.programs[0].codes[0].compute, 0U);
    EXPECT_EQ(graphics::ShaderPackage::read(graphics::ShaderPackageWriter::write(kept))->getPrograms()[0].kind, graphics::ShaderPackage::kComputeKind);
    EXPECT_FALSE(readError(bytes).has_value());

    contents.layouts[1].storageBuffers[0].stage = graphics::ShaderPackage::kVertexStage;
    EXPECT_EQ(readError(test::ShaderPackages::write(contents)), Problem::Stage);
}

// Every program of the engine, of 2D and of 3D, fits what the smallest device of its target promises, so each links there: what OpenGL ES 3.0 and WebGL2 guarantee in the render programs without storage buffers, and `Device::kMinStorageBuffers` with the textures and samplers of WebGPU in the others. The shader language keeps every uniform in a block, and a reflection holds every binding that a stage declares, read or not.
TEST_F(ShaderTest, EveryProgramOfTheEngineFitsTheSmallestDeviceOfItsTarget) {
    std::vector<std::vector<std::uint8_t>> packages;
    for (const std::span<const std::uint8_t> embedded : {core::EmbeddedFiles::getSpriteShader(), core::EmbeddedFiles::getTextShader(), core::EmbeddedFiles::getMeshShader(), core::EmbeddedFiles::getBlendShader(), core::EmbeddedFiles::getCompositeShader(), core::EmbeddedFiles::getFilterShader(), core::EmbeddedFiles::getLightShader(), core::EmbeddedFiles::getMetaballShader(), core::EmbeddedFiles::getFieldShader(), core::EmbeddedFiles::getProgressiveShader(), core::EmbeddedFiles::getRecolorShader(), core::EmbeddedFiles::getEffectShader(), core::EmbeddedFiles::getShapeShader(), core::EmbeddedFiles::getBoxShader(), core::EmbeddedFiles::getBackdropShader(), core::EmbeddedFiles::getGlassShader(), core::EmbeddedFiles::getStreamShader(), core::EmbeddedFiles::getTexelsShader()}) {
        packages.emplace_back(embedded.begin(), embedded.end());
    }

    const std::filesystem::path folder = test::TestPaths::getShaders() / "haylen-shaders";
    ASSERT_TRUE(std::filesystem::is_directory(folder)) << folder;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() == ".shader") {
            packages.push_back(test::TestFiles::read(entry.path()));
        }
    }

    std::size_t programs = 0;
    for (std::vector<std::uint8_t>& bytes : packages) {
        const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(std::move(bytes));
        std::set<std::size_t> checked;
        for (const graphics::ShaderPackage::Program& program : package->getPrograms()) {
            for (const graphics::ShaderPackage::Code& code : program.codes) {
                // The programs share their reflections, and each one is checked once.
                if (!checked.insert(code.layout).second) {
                    continue;
                }

                const graphics::ShaderPackage::Layout layout = package->getLayout(code.layout);
                const bool runsEverywhere = program.kind == graphics::ShaderPackage::kRenderKind && layout.storageBuffers.empty();
                const std::string passed = runsEverywhere ? findPassedGuarantee(layout) : findPassedStoragePromise(package->getName(), layout);
                EXPECT_TRUE(passed.empty()) << "The program \"" << package->getName() << "/" << program.name << "\" needs more than the smallest device of its target promises: " << passed << ".";
            }
            ++programs;
        }
    }

    EXPECT_GT(programs, 1000U);
}

// A package reads its index alone, and the code of a program decodes on the queue of preparations, only the chunks of the programs that a draw asks for, while the programs share one reflection and one interface for each target.
TEST_F(ShaderTest, DecodesTheCodeOfAProgramOnlyWhenItIsAskedFor) {
    // Forty copies of the program with sources of their own fill several chunks of each target.
    Contents contents = test::ShaderPackages::small();
    std::vector<graphics::ShaderPackageWriter::Source> metal{contents.sources[0]};
    std::vector<graphics::ShaderPackageWriter::Source> glsl{contents.sources[1]};
    for (int copy = 0; copy < 40; ++copy) {
        graphics::ShaderPackage::Program program = contents.programs.front();
        program.name = contents.names.emplace_back(std::format("sprite_{}", copy));
        metal.push_back({.target = test::ShaderPackages::kMetalMacos, .code = test::ShaderPackages::bytes(std::format("void main() {{ /* {} */ }}", copy))});
        glsl.push_back({.target = test::ShaderPackages::kGlsl430, .code = test::ShaderPackages::bytes(std::format("void main() {{ /* {} */ }}", copy))});
        program.codes[0].vertex = program.codes[0].fragment = metal.size() - 1;
        program.codes[1].vertex = program.codes[1].fragment = glsl.size() - 1;
        contents.programs.push_back(std::move(program));
    }

    for (graphics::ShaderPackage::Program& program : contents.programs) {
        program.codes[1].vertex = program.codes[1].fragment = program.codes[1].vertex + metal.size();
    }

    contents.sources = metal;
    contents.sources.insert(contents.sources.end(), glsl.begin(), glsl.end());
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(contents));
    const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
    const std::shared_ptr<const graphics::ShaderPackage>& package = resource->package;
    EXPECT_EQ(package->getChunkCount(), 6U);
    EXPECT_EQ(package->getDecodedChunkCount(), 0U);
    EXPECT_EQ(resource->reflections->layouts.size(), 1U);
    EXPECT_EQ(resource->reflections->interfaces.size(), 2U);
    gpu::NullDevice device(gpu::Language::MetalMacos);
    EXPECT_EQ(&resource->getLayout("sprite_39", device), &resource->getLayout("sprite", device));

    test::EngineFixture fixture;
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    static_cast<void>(resource->getProgram(device, preparations, "sprite_39"));
    EXPECT_EQ(package->getDecodedChunkCount(), 1U);
    EXPECT_TRUE(resource->decodes.empty());

    // A device of another language that takes the place of the one that asked for a program reads the code of its own language.
    static_cast<void>(resource->request(device, preparations, "sprite"));
    EXPECT_EQ(resource->decodes.at("sprite").language, gpu::Language::MetalMacos);
    gpu::NullDevice replacement(gpu::Language::Glsl430);
    static_cast<void>(resource->request(replacement, preparations, "sprite"));
    EXPECT_EQ(resource->decodes.at("sprite").language, gpu::Language::Glsl430);
    EXPECT_NE(resource->getProgram(replacement, preparations, "sprite").program.get().id, 0U);
    EXPECT_TRUE(resource->decodes.empty());
}

// A decode that found no memory is tried again by the next draw, while the code of a damaged package stays refused without another decode.
TEST_F(ShaderTest, DecodesAProgramAgainAfterAMomentWithoutMemory) {
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small()));
    const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
    gpu::NullDevice device(gpu::Language::MetalMacos);
    test::EngineFixture fixture;
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    // clang-format off
    const auto failDecode = [&](const std::exception_ptr& failure) {
        const graphics::ShaderResource::Decode& decode = resource->request(device, preparations, "sprite");
        decode.task.wait();
        decode.outcome->failure = failure;
    };
    // clang-format on
    failDecode(std::make_exception_ptr(std::bad_alloc()));
    EXPECT_TRUE(resource->isProgramReady(device, preparations, "sprite")) << "Making the program tells why it failed.";
    EXPECT_THROW(static_cast<void>(resource->getProgram(device, preparations, "sprite")), std::bad_alloc);
    EXPECT_NE(resource->getProgram(device, preparations, "sprite").program.get().id, 0U);

    resource->compiled.clear();
    failDecode(std::make_exception_ptr(graphics::ShaderPackageError(graphics::ShaderPackageError::Problem::Code)));
    EXPECT_THROW(static_cast<void>(resource->getProgram(device, preparations, "sprite")), graphics::ShaderPackageError);
    EXPECT_THROW(static_cast<void>(resource->getProgram(device, preparations, "sprite")), graphics::ShaderPackageError);
}

// A package keeps the chunks used last within a bound and lets the others go, which decode again when they are asked for, while whoever holds the code of a source keeps its chunk.
TEST_F(ShaderTest, KeepsOnlyTheDecodedChunksUsedLast) {
    constexpr std::size_t kChunks = 12;
    constexpr std::size_t kChunkSources = graphics::ShaderPackageWriter::chunkSourcesOf(test::ShaderPackages::kPort);
    constexpr std::size_t kChunkBytes = std::size_t{1} << 20;
    static_assert(kChunks * kChunkBytes > graphics::ShaderPackage::kMaxKeptBytes);
    Contents contents = test::ShaderPackages::withTarget(test::ShaderPackages::kPort, test::ShaderPackages::bytes("PORT"), {{.slot = 1, .set = 0, .binding = 1}, {.slot = 1, .set = 0, .binding = 2}, {.slot = 1, .set = 0, .binding = 3}});
    const std::size_t first = contents.sources.size() - 1;
    contents.sources.back().code.assign(kChunkBytes / kChunkSources, std::byte{1});
    while (contents.sources.size() < first + kChunks * kChunkSources) {
        contents.sources.push_back({.target = test::ShaderPackages::kPort, .code = std::vector<std::byte>(kChunkBytes / kChunkSources, static_cast<std::byte>(contents.sources.size()))});
    }

    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(test::ShaderPackages::write(contents));
    const graphics::ShaderPackage::SourceBytes held = package->getSource(first);
    const std::weak_ptr<const std::vector<std::byte>> second = package->getSource(first + kChunkSources).chunk;
    EXPECT_FALSE(second.expired());
    for (std::size_t chunk = 2; chunk < kChunks; ++chunk) {
        EXPECT_TRUE(std::ranges::equal(package->getSource(first + chunk * kChunkSources).code, contents.sources[first + chunk * kChunkSources].code));
    }

    EXPECT_EQ(package->getDecodedChunkCount(), kChunks);
    EXPECT_TRUE(second.expired());
    EXPECT_TRUE(std::ranges::equal(held.code, contents.sources[first].code));

    static_cast<void>(package->getSource(first + (kChunks - 1) * kChunkSources));
    EXPECT_EQ(package->getDecodedChunkCount(), kChunks);
    EXPECT_TRUE(std::ranges::equal(package->getSource(first + kChunkSources).code, contents.sources[first + kChunkSources].code));
    EXPECT_EQ(package->getDecodedChunkCount(), kChunks + 1);
}

// The properties of a package reach the shader as they are, its flags hold no bit the format does not know, and a range holds two finite numbers, the smaller first.
TEST_F(ShaderTest, ReadsThePropertiesOfAPackageAndRefusesDamagedOnes) {
    Contents contents = test::ShaderPackages::small();
    contents.properties = {{.name = "tint", .color = true, .ranged = true, .minimum = -1.0F, .maximum = 4.0F, .unit = "nits", .group = "Look"}, {.name = "mask", .options = {"off", "on"}}};
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(contents));
    ASSERT_EQ(shader.getProperties().size(), 2U);
    const graphics::Shader::Property& tint = shader.getProperties()[0];
    EXPECT_EQ(tint.name, "tint");
    EXPECT_TRUE(tint.color);
    ASSERT_TRUE(tint.range.has_value());
    EXPECT_FLOAT_EQ(tint.range->min, -1.0F);
    EXPECT_FLOAT_EQ(tint.range->max, 4.0F);
    EXPECT_EQ(tint.unit, "nits");
    EXPECT_EQ(tint.group, "Look");
    EXPECT_EQ(shader.getProperties()[1].options, (std::vector<std::string>{"off", "on"}));

    // A package that keeps some programs keeps every property.
    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(test::ShaderPackages::write(contents));
    const Contents kept = graphics::ShaderPackageWriter::keep(*package, [](const graphics::ShaderPackage::Program& program) { return program.name == "sprite"; });
    EXPECT_EQ(kept.properties.size(), 2U);

    EXPECT_EQ(changeError([](Contents& changed) { changed.properties = {{.name = "tint", .ranged = true, .minimum = 2.0F, .maximum = 1.0F}}; }), Problem::Structure);
    EXPECT_EQ(changeError([](Contents& changed) { changed.properties = {{.name = "tint", .ranged = true, .minimum = 0.0F, .maximum = std::numeric_limits<float>::infinity()}}; }), Problem::Structure);

    // The flags of the first property follow the name of the package, the count of its features and of its properties, and the name of the property.
    Contents flagged = test::ShaderPackages::small();
    flagged.properties = {{.name = "tint"}};
    const std::vector<std::uint8_t> written = test::ShaderPackages::write(flagged);
    std::vector<std::uint8_t> index = test::ShaderPackages::index(written);
    const std::size_t flags = 2 + flagged.name.size() + 1 + 2 + 2 + 4;
    ASSERT_EQ(index.at(flags), 0U);
    EXPECT_EQ(readError(test::ShaderPackages::withIndex(written, index)), std::nullopt);
    index[flags] = 4;
    EXPECT_EQ(readError(test::ShaderPackages::withIndex(written, index)), Problem::Structure);
}

// A package that keeps its programs keeps the stream frames of their reflections, and a frame that names a texture or a conversion block that its reflection lacks is refused.
TEST_F(ShaderTest, ReadsAndKeepsTheStreamFramesOfAReflectionAndRefusesFramesOfNoTexture) {
    Contents contents = test::ShaderPackages::small();
    contents.layouts[0].textures.push_back({.name = "video_chroma", .stage = 1, .slot = 2});
    contents.layouts[0].frames.push_back({.name = "mask", .stage = 1, .texture = 1, .planes = graphics::ShaderPackage::Frame::Planes{.chroma = 2, .conversion = 1}});
    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(test::ShaderPackages::write(contents));
    const Contents kept = graphics::ShaderPackageWriter::keep(*package, [](const graphics::ShaderPackage::Program& program) { return program.name == "sprite"; });
    const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(graphics::ShaderPackageWriter::write(kept));

    const graphics::ShaderPackage::Layout layout = read->getLayout(0);
    ASSERT_EQ(layout.frames.size(), 1U);
    const graphics::ShaderPackage::Frame& frame = layout.frames[0];
    EXPECT_EQ(frame.name, "mask");
    EXPECT_EQ(frame.texture, 1);
    ASSERT_TRUE(frame.planes.has_value());
    EXPECT_EQ(frame.planes->chroma, 2);
    EXPECT_EQ(frame.planes->conversion, 1);
    EXPECT_EQ(changeError([](Contents& changed) { changed.layouts[0].frames.push_back({.name = "video", .stage = 1, .texture = 1, .planes = graphics::ShaderPackage::Frame::Planes{.chroma = 1, .conversion = 5}}); }), Problem::Structure);
    EXPECT_EQ(changeError([](Contents& changed) { changed.layouts[0].frames.push_back({.name = "video", .stage = 1, .texture = 7}); }), Problem::Structure);
}

// The uniforms that the compiler marks as read reach the shader in the order of their names, without those whose value changes no output, and a mark that is neither 0 nor 1 is refused.
TEST_F(ShaderTest, ReadsTheUniformsThatItsProgramsRead) {
    Contents contents = test::ShaderPackages::small();
    layout(contents).blocks[0].size = 32;
    layout(contents).blocks[0].members = {{.name = "tint", .type = "vec4", .count = 1, .offset = 0, .read = true}, {.name = "glow", .type = "vec4", .count = 1, .offset = 16}};
    const std::vector<std::uint8_t> written = test::ShaderPackages::write(contents);
    const graphics::Shader shader = graphics::Shader::parse(written);
    EXPECT_EQ(shader.getReadUniforms(), std::vector<std::string>{"tint"});
    EXPECT_TRUE(shader.readsUniform("tint"));
    EXPECT_FALSE(shader.readsUniform("glow"));
    EXPECT_EQ(shader.getUniforms().size(), 2U);

    // The mark of the last member follows its name, its type and the count, the offset and the stride of its elements.
    std::vector<std::uint8_t> index = test::ShaderPackages::index(written);
    const std::string_view glow = "glow";
    const auto name = std::ranges::search(index, glow, {}, {}, [](char letter) { return static_cast<std::uint8_t>(letter); });
    ASSERT_FALSE(name.empty());
    const auto mark = static_cast<std::size_t>(name.begin() - index.begin()) + glow.size() + 2 + 4 + 12;
    ASSERT_EQ(index.at(mark), 0U);
    index[mark] = 2;
    EXPECT_EQ(readError(test::ShaderPackages::withIndex(written, index)), Problem::Structure);
}

// The chunks of a target compress with its dictionary while the target spans more than one chunk and its sources hold ten times the bytes of the dictionary, and a package that keeps some programs keeps the dictionary while their sources still do.
TEST_F(ShaderTest, CompressesTheChunksOfATargetWithItsDictionaryWhileItsSourcesHoldEnoughBytes) {
    Contents contents = test::ShaderPackages::small();
    const std::vector<std::byte> line = test::ShaderPackages::bytes("frag_color = texture(sampler2D(mask, mask_sampler), uv) * tint;\n");
    std::vector<std::byte> dictionary;
    while (dictionary.size() < 16384) {
        dictionary.insert(dictionary.end(), line.begin(), line.end());
    }

    // Each program of a stage of its own reads code of 8 KiB, so the sources of all of them hold more than ten times the dictionary and those of the first eighteen less, over two chunks.
    const graphics::ShaderPackage::Program first = sprite(contents);
    std::set<std::string, std::less<>> few;
    for (std::size_t copy = 0; copy < 4 * graphics::ShaderPackageWriter::chunkSourcesOf(test::ShaderPackages::kGlsl430); ++copy) {
        std::vector<std::byte> code = test::ShaderPackages::bytes(std::format("// The stage {}.\n", copy));
        while (code.size() < 8192) {
            code.insert(code.end(), line.begin(), line.end());
        }

        contents.sources.push_back({.target = test::ShaderPackages::kGlsl430, .code = std::move(code)});
        graphics::ShaderPackage::Program program{.name = contents.names.emplace_back(std::format("stage_{}", copy)), .program = first.program};
        if (copy < 18) {
            few.emplace(program.name);
        }

        program.codes.push_back(first.codes.back());
        program.codes.back().fragment = contents.sources.size() - 1;
        contents.programs.push_back(std::move(program));
    }

    contents.dictionaries.emplace(test::ShaderPackages::kGlsl430, dictionary);
    const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read(test::ShaderPackages::write(contents));
    const std::size_t last = package->getSources().size() - 1;
    EXPECT_TRUE(std::ranges::equal(*package->getSourceDictionary(last), dictionary));
    EXPECT_EQ(package->getSourceDictionary(0), nullptr);
    EXPECT_TRUE(std::ranges::equal(package->getSource(last).code, contents.sources.back().code));

    const Contents all = graphics::ShaderPackageWriter::keep(*package, [](const graphics::ShaderPackage::Program& program) { return program.name != "sprite"; });
    const std::shared_ptr<const graphics::ShaderPackage> kept = graphics::ShaderPackage::read(graphics::ShaderPackageWriter::write(all));
    EXPECT_TRUE(std::ranges::equal(*kept->getSourceDictionary(kept->getSources().size() - 1), dictionary));

    const Contents some = graphics::ShaderPackageWriter::keep(*package, [&few](const graphics::ShaderPackage::Program& program) { return few.contains(program.name); });
    const std::shared_ptr<const graphics::ShaderPackage> fewer = graphics::ShaderPackage::read(graphics::ShaderPackageWriter::write(some));
    EXPECT_EQ(fewer->getSourceDictionary(fewer->getSources().size() - 1), nullptr);
    EXPECT_TRUE(std::ranges::equal(fewer->getSource(fewer->getSources().size() - 1).code, package->getSource(19).code));
}

// Keeping programs, as the content tool does for the features of 3D of an app, decodes only the chunks that hold their code, and the kept package holds the code of those programs and no other.
TEST_F(ShaderTest, KeepsProgramsByDecodingOnlyTheChunksOfTheirCode) {
    const std::vector<std::uint8_t> bytes = test::TestFiles::read(test::TestPaths::getShaders() / "haylen-shaders" / "water3d.shader");
    const std::shared_ptr<const graphics::ShaderPackage> full = graphics::ShaderPackage::read(bytes);
    const std::string_view first = full->getPrograms().front().name;
    const std::string_view last = full->getPrograms().back().name;
    // clang-format off
    const std::vector<std::uint8_t> written = graphics::ShaderPackageWriter::strip(*full, [&first, &last](const graphics::ShaderPackage::Program& program) {
        return program.name == first || program.name == last;
    }, std::nullopt);
    // clang-format on
    ASSERT_GT(full->getChunkCount(), 4U * full->getTargets().size()) << "A package of so few chunks shows nothing.";
    EXPECT_GT(full->getDecodedChunkCount(), 0U);
    EXPECT_LE(full->getDecodedChunkCount(), 2U * full->getTargets().size() * 2U);

    // The kept package holds only the sources and the reflections that the codes of the two programs use.
    std::set<std::size_t> sources;
    std::set<std::size_t> layouts;
    for (const graphics::ShaderPackage::Program& program : full->getPrograms()) {
        if (program.name != first && program.name != last) {
            continue;
        }

        for (const graphics::ShaderPackage::Code& code : program.codes) {
            sources.insert({code.vertex, code.fragment});
            layouts.insert(code.layout);
        }
    }

    const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(written);
    ASSERT_EQ(read->getPrograms().size(), 2U);
    EXPECT_EQ(read->getSources().size(), sources.size());
    EXPECT_EQ(read->getReflections().size(), layouts.size());
    expectSameCode(*read, *full);
}

// Leaving languages out, as every build of an app does, copies the chunks of the others as they are, so it decodes nothing, never makes a package larger and gives the same bytes each time, and a package without a language of the app is refused.
TEST_F(ShaderTest, CopiesTheChunksOfTheLanguagesThatStay) {
    const std::vector<std::uint8_t> bytes = test::TestFiles::read(test::TestPaths::getShaders() / "haylen-shaders" / "water3d.shader");
    const std::shared_ptr<const graphics::ShaderPackage> full = graphics::ShaderPackage::read(bytes);
    const auto every = [](const graphics::ShaderPackage::Program&) { return true; };
    for (const std::uint8_t target : full->getTargets()) {
        const std::vector<std::uint8_t> written = graphics::ShaderPackageWriter::strip(*full, every, std::vector{target});
        const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(written);
        EXPECT_LE(written.size(), bytes.size());
        EXPECT_EQ(read->getTargets(), std::vector{target});
        EXPECT_TRUE(std::ranges::all_of(read->getSources(), [target](const graphics::ShaderPackage::Source& source) { return source.target == target; }));
        EXPECT_EQ(graphics::ShaderPackageWriter::strip(*read, every, std::vector{target}), written);
        EXPECT_EQ(read->getDecodedChunkCount(), 0U);
        expectSameCode(*read, *full);
    }

    const std::shared_ptr<const graphics::ShaderPackage> untouched = graphics::ShaderPackage::read(bytes);
    const std::vector<std::uint8_t> whole = graphics::ShaderPackageWriter::strip(*untouched, every, std::nullopt);
    EXPECT_EQ(untouched->getDecodedChunkCount(), 0U);
    EXPECT_LE(whole.size(), bytes.size());
    expectSameCode(*graphics::ShaderPackage::read(whole), *untouched);
    EXPECT_THROW(static_cast<void>(graphics::ShaderPackageWriter::strip(*full, every, std::vector{test::ShaderPackages::kPort})), std::invalid_argument);
}

// The parts of a package that a language alone reads lie together, so a device plays with its own part and with what several share, whatever stands in the place of the others.
TEST_F(ShaderTest, NamesTheBytesThatEachLanguageReadsAlone) {
    const std::vector<std::uint8_t> bytes = test::TestFiles::read(test::TestPaths::getShaders() / "haylen-shaders" / "water3d.shader");
    const std::shared_ptr<const graphics::ShaderPackage> full = graphics::ShaderPackage::read(bytes);
    const std::vector<graphics::ShaderPackage::Range>& ranges = full->getRanges();
    std::uint64_t end = 0;
    for (const graphics::ShaderPackage::Range& range : ranges) {
        EXPECT_EQ(range.offset, end);
        end += range.size;
    }

    EXPECT_EQ(end, bytes.size());
    EXPECT_FALSE(ranges.front().target) << "Every device reads the index.";
    EXPECT_LE(ranges.size(), 2 * full->getTargets().size() + 1);
    for (const std::uint8_t target : full->getTargets()) {
        std::vector<std::uint8_t> partial = bytes;
        for (const graphics::ShaderPackage::Range& range : ranges) {
            if (range.target && *range.target != target) {
                std::fill_n(partial.begin() + static_cast<std::ptrdiff_t>(range.offset), static_cast<std::ptrdiff_t>(range.size), std::uint8_t{0});
            }
        }

        const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(partial);
        for (std::size_t source = 0; source < full->getSources().size(); ++source) {
            if (full->getSources()[source].target == target) {
                EXPECT_TRUE(std::ranges::equal(read->getSource(source).code, full->getSource(source).code)) << source;
            }
        }
    }
}

// A device that lacks the code of the languages it does not run, as a release delivers it, loads a package all the same, and a load whose bytes are on their way asks for all of them before it stops at the first one.
TEST_F(ShaderTest, LoadsTheCodeOfOneLanguageAlone) {
    const std::vector<std::uint8_t> bytes = test::TestFiles::read(test::TestPaths::getShaders() / "haylen-shaders" / "water3d.shader");
    const std::shared_ptr<const graphics::ShaderPackage> full = graphics::ShaderPackage::read(bytes);
    for (const std::uint8_t target : full->getTargets()) {
        std::size_t needed = 0;
        std::vector<graphics::ShaderPackage::Range> absent;
        for (const graphics::ShaderPackage::Range& range : full->getRanges()) {
            if (range.target && *range.target != target) {
                absent.push_back(range);
            } else {
                ++needed;
            }
        }

        DeliveredReader file(bytes, absent);
        file.waits = true;
        EXPECT_THROW(static_cast<void>(graphics::ShaderPackage::load(file, target)), io::PackageReader::Waiting);
        EXPECT_EQ(file.asked, needed);

        file.waits = false;
        const std::shared_ptr<const graphics::ShaderPackage> loaded = graphics::ShaderPackage::load(file, target);
        for (std::size_t source = 0; source < full->getSources().size(); ++source) {
            if (full->getSources()[source].target == target) {
                EXPECT_TRUE(std::ranges::equal(loaded->getSource(source).code, full->getSource(source).code)) << source;
            }
        }

        for (const graphics::ShaderPackage::Range& range : absent) {
            EXPECT_THROW(loaded->checkCode(range.target), std::runtime_error);
        }
    }
}

// Leaving one program out decodes only the chunk that held its code beside the code of others, and copies every other chunk.
TEST_F(ShaderTest, CompressesOnlyTheChunksThatLoseAProgram) {
    const Contents contents = test::ShaderPackages::withStages(64);
    const std::vector<std::uint8_t> bytes = test::ShaderPackages::write(contents);
    const std::shared_ptr<const graphics::ShaderPackage> full = graphics::ShaderPackage::read(bytes);
    ASSERT_GE(full->getChunkCount(), 4U);
    const std::vector<std::uint8_t> written = graphics::ShaderPackageWriter::strip(*full, [](const graphics::ShaderPackage::Program& program) { return program.name != "stage_20"; }, std::nullopt);
    EXPECT_EQ(full->getDecodedChunkCount(), 1U);
    EXPECT_LT(written.size(), bytes.size());

    const std::shared_ptr<const graphics::ShaderPackage> read = graphics::ShaderPackage::read(written);
    EXPECT_EQ(read->getChunkCount(), full->getChunkCount());
    EXPECT_EQ(read->getPrograms().size(), full->getPrograms().size() - 1);
    EXPECT_EQ(read->getSources().size(), full->getSources().size() - 1);
    expectSameCode(*read, *full);
}

// The renderer makes each of its programs the first time a draw needs it, so starting an engine compiles no shader and a frame of sprites compiles only the sprite program.
TEST_F(ShaderTest, MakesTheProgramsOfTheRendererWhenDrawsFirstNeedThem) {
    test::EngineFixture fixture;
    // clang-format off
    const auto shaders = [&fixture] {
        std::vector<graphics::Device::Pool> pools;
        fixture.engine().getGraphics().readPools(pools);
        for (const graphics::Device::Pool& pool : pools) {
            if (pool.name == "programs") {
                return pool.used;
            }
        }

        return -1;
    };
    // clang-format on
    EXPECT_EQ(shaders(), 0);

    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&texture](core::Engine& engine) {
        engine.getService<haylen::graphics2d::Renderer2D>().beginScreen();
        engine.getService<haylen::graphics2d::Renderer2D>().draw({.texture = texture});
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(shaders(), 1);
}

// The frame thread finds a program by its name without building a string of it, so handing a program of a long name to the GPU device once its decode ended, asking for it and making it again allocate nothing, whatever frame the decode ends in.
TEST_F(ShaderTest, FindsProgramsOfLongNamesWithoutAllocating) {
    constexpr std::string_view kName = "sprite_with_a_name_longer_than_any_string_keeps_inline";
    graphics::ShaderPackageWriter::Contents contents = test::ShaderPackages::small();
    contents.programs[0].name = kName;
    contents.programs[0].program = kName;
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(contents));
    test::EngineFixture fixture;
    graphics::Device& graphics = fixture.engine().getGraphics();
    shader.request(graphics, kName);
    EXPECT_EQ(graphics.getPreparations().drain(), nullptr);
    gpu::NullDevice metal(gpu::Language::MetalMacos);
    static_cast<void>(shader.getResource()->getProgram(metal, graphics.getPreparations(), kName));

    const test::AllocationTracker tracker;
    graphics.processPreparations();
    EXPECT_TRUE(shader.hasProgram(kName));
    shader.request(graphics, kName);
    static_cast<void>(shader.getResource()->getProgram(metal, graphics.getPreparations(), kName));
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A program that requires the subgroup functions draws only on a device with them, names the capability that a device without them lacks and starts compiling ahead only where it draws, while a requirement that the format does not know damages the package.
TEST_F(ShaderTest, MakesAProgramThatRequiresSubgroupsOnlyOnADeviceWithThem) {
    Contents contents = test::ShaderPackages::small();
    sprite(contents).requirements = graphics::ShaderPackage::kSubgroupsRequirement;
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(contents));
    test::EngineFixture fixture;
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    gpu::NullDevice lacking(gpu::Language::MetalMacos, gpu::NullDevice::getDefaultCapabilities(), gpu::Api::Metal);
    try {
        static_cast<void>(shader.getResource()->getProgram(lacking, preparations, "sprite"));
        ADD_FAILURE() << "A program that requires subgroups was made on a device without them.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The shader \"small\" calls the subgroup functions of the program \"sprite\", which the graphics API \"metal\" of this device lacks. Check \"subgroups\" of \"graphics.capabilities()\" before drawing with it.");
    }

    shader.getResource()->prepare(lacking, preparations, "sprite");
    EXPECT_EQ(lacking.getPreparedPrograms(), 0);
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.subgroups = true;
    gpu::NullDevice having(gpu::Language::MetalMacos, capabilities, gpu::Api::Metal);
    EXPECT_NO_THROW(static_cast<void>(shader.getResource()->getProgram(having, preparations, "sprite")));

    EXPECT_EQ(changeError([](Contents& changed) { sprite(changed).requirements = 8; }), Problem::Structure);
}

// A program whose vertex stage requires multiview draws two views on a device with them and only in the passes of two views of its caller, while a program without it draws in passes of one view alone.
TEST_F(ShaderTest, DrawsAProgramThatRequiresMultiviewOnlyInPassesOfTwoViews) {
    Contents contents = test::ShaderPackages::small();
    sprite(contents).requirements = graphics::ShaderPackage::kMultiviewRequirement;
    const graphics::Shader views = graphics::Shader::parse(test::ShaderPackages::write(contents));
    const graphics::Shader plain = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small()));
    test::EngineFixture fixture;
    graphics::Device& graphics = fixture.engine().getGraphics();

    EXPECT_EQ(views.getProgram(graphics, "sprite", gpu::Device::kMultiviewViews).views, gpu::Device::kMultiviewViews);
    try {
        static_cast<void>(views.getProgram(graphics, "sprite"));
        ADD_FAILURE() << "A program of two views was drawn in a pass of one view.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The shader \"small\" draws the program \"sprite\" only in passes of two views, since its vertex stage requires \"multiview\", and it is drawn in a pass of one view here. Draw it with a shader whose stages require no \"multiview\".");
    }

    EXPECT_EQ(plain.getProgram(graphics, "sprite").views, 1);
    try {
        static_cast<void>(plain.getProgram(graphics, "sprite", gpu::Device::kMultiviewViews));
        ADD_FAILURE() << "A program of one view was drawn in a pass of two views.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The shader \"small\" draws the program \"sprite\" in passes of one view, and it is drawn in a pass of 2 views here. Declare \"@requires multiview\" in its vertex stage.");
    }
}

// A program of two views that reads the face of its triangles draws only on a device that tells the face in such a pass, and on another one it names the capability and starts compiling nothing ahead.
TEST_F(ShaderTest, MakesAProgramOfTwoViewsThatReadsTheFaceOnlyWhereTheDeviceTellsIt) {
    Contents contents = test::ShaderPackages::withTarget(test::ShaderPackages::kDxil, test::ShaderPackages::bytes("DXBC SV_IsFrontFace"), {{.slot = 1, .set = 0, .binding = 1}, {.slot = 1, .set = 0, .binding = 1}, {.slot = 1, .set = 0, .binding = 1}});
    sprite(contents).requirements = graphics::ShaderPackage::kMultiviewRequirement;
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(contents));
    test::EngineFixture fixture;
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    gpu::NullDevice telling(gpu::Language::Dxil, capabilities, gpu::Api::Direct3D12);
    EXPECT_NO_THROW(static_cast<void>(shader.getResource()->getProgram(telling, preparations, "sprite")));

    capabilities.multiviewFaces = false;
    const graphics::Shader other = graphics::Shader::parse(test::ShaderPackages::write(contents));
    gpu::NullDevice blind(gpu::Language::Dxil, capabilities, gpu::Api::Direct3D12);
    EXPECT_TRUE(fixture.frameUntil([&] { return other.getResource()->isProgramReady(blind, preparations, "sprite"); }, std::chrono::seconds(30)));
    EXPECT_EQ(blind.getPreparedPrograms(), 0);
    try {
        static_cast<void>(other.getResource()->getProgram(blind, preparations, "sprite"));
        ADD_FAILURE() << "A program of two views that reads the face was made on a device that does not tell it.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The shader \"small\" reads \"gl_FrontFacing\" in the program \"sprite\", which draws two views in one pass, and the graphics API \"direct3D12\" of this device tells no face in such a pass. Check \"multiviewFaces\" of \"graphics.capabilities()\" and draw each view in a pass of its own.");
    }
}

// A package compiled without the language of the device names the program and the command that compiles it again, and only the programs with code in the language of the device start compiling ahead.
TEST_F(ShaderTest, NamesTheLanguageAProgramLacks) {
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small()));
    test::EngineFixture fixture;
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    gpu::NullDevice gles(gpu::Language::Glsl300es);
    try {
        static_cast<void>(shader.getResource()->getProgram(gles, preparations, "sprite"));
        ADD_FAILURE() << "A program without the language of the device was made.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The shader program \"small/sprite\" has no code for the graphics API that this device draws with. Run the app with \"haylen app run\", which compiles its shaders again.");
    }

    shader.getResource()->prepare(gles, preparations, "sprite");
    EXPECT_EQ(gles.getPreparedPrograms(), 0);
    gpu::NullDevice metal(gpu::Language::MetalMacos);
    const graphics::ShaderResource::Decode& decode = shader.getResource()->request(metal, preparations, "sprite");
    decode.task.wait();
    shader.getResource()->prepare(metal, preparations, "sprite");
    EXPECT_EQ(metal.getPreparedPrograms(), 1);
    EXPECT_NE(shader.getResource()->getProgram(metal, preparations, "sprite").program.get().id, 0U);
}

// The targets of SPIR-V and of a port hold the code as its bytes, the words of a module or whatever the shader tool of the port wrote in any count, and name the descriptor set and the binding of every slot, which reach the device as they are.
TEST_F(ShaderTest, ReadsTheCodeAndTheDescriptorSetsOfSpirvAndOfAPort) {
    struct Case {
        std::string_view name{};
        gpu::Language language = gpu::Language::None;
        gpu::Api api = gpu::Api::None;
        std::uint8_t target = 0;
        std::vector<std::byte> code{};
        std::vector<graphics::ShaderPackage::Binding> bindings{};
    };

    const std::vector<Case> cases{
        {"SPIR-V", gpu::Language::Spirv, gpu::Api::Vulkan, test::ShaderPackages::kSpirv, {std::byte{0x03}, std::byte{0x02}, std::byte{0x23}, std::byte{0x07}, std::byte{0x00}, std::byte{0x00}, std::byte{0x01}, std::byte{0x00}}, getSpirvBindings()},
        {"port", gpu::Language::Port, gpu::Api::Port, test::ShaderPackages::kPort, test::ShaderPackages::bytes("PORTS"), {{.slot = 1, .set = 2, .binding = 3}, {.slot = 1, .set = 4, .binding = 5}, {.slot = 1, .set = 4, .binding = 6}}},
    };
    test::EngineFixture fixture;
    for (const Case& read : cases) {
        SCOPED_TRACE(read.name);
        const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::withTarget(read.target, read.code, read.bindings)));
        gpu::NullDevice device(read.language, gpu::NullDevice::getDefaultCapabilities(), read.api);
        const gpu::NullDevice::ProgramRecord& record = device.getProgramRecord(shader.getResource()->getProgram(device, fixture.engine().getGraphics().getPreparations(), "sprite").program.get());
        EXPECT_EQ(record.vertexBytes, read.code.size());
        EXPECT_EQ(record.fragmentBytes, read.code.size());
        ASSERT_EQ(record.blocks.size(), 1U);
        EXPECT_EQ(record.blocks.front().set, read.bindings[0].set);
        EXPECT_EQ(record.blocks.front().binding, read.bindings[0].binding);
        ASSERT_EQ(record.textures.size(), 1U);
        EXPECT_EQ(record.textures.front().set, read.bindings[1].set);
        EXPECT_EQ(record.textures.front().binding, read.bindings[1].binding);
        ASSERT_EQ(record.samplers.size(), 1U);
        EXPECT_EQ(record.samplers.front().set, read.bindings[2].set);
        EXPECT_EQ(record.samplers.front().binding, read.bindings[2].binding);
    }
}

TEST_F(ShaderTest, RefusesASpirvModuleThatHoldsNoWholeWords) {
    const graphics::Shader broken = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::withTarget(test::ShaderPackages::kSpirv, std::vector<std::byte>(6), getSpirvBindings())));
    test::EngineFixture fixture;
    gpu::NullDevice vulkan(gpu::Language::Spirv);
    EXPECT_THROW(static_cast<void>(broken.getResource()->getProgram(vulkan, fixture.engine().getGraphics().getPreparations(), "sprite")), graphics::ShaderPackageError);
}

// The variants that differ only in features of "@constant" share one code, and the program of each takes the bits of its key that are constants, which the device sets as its specialization constants, while the features of defines stay out.
TEST_F(ShaderTest, HandsTheDeviceTheConstantsOfTheKeyOfAVariant) {
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(withConstants(8)));
    test::EngineFixture fixture;
    gpu::NullDevice vulkan(gpu::Language::Spirv);
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    EXPECT_EQ(vulkan.getProgramRecord(shader.getResource()->getProgram(vulkan, preparations, "sprite").program.get()).constants, 0U);
    EXPECT_EQ(vulkan.getProgramRecord(shader.getResource()->getProgram(vulkan, preparations, "sprite_fog_tint").program.get()).constants, 0b010U);
    EXPECT_EQ(vulkan.getProgramRecord(shader.getResource()->getProgram(vulkan, preparations, "sprite_tint_glow").program.get()).constants, 0b110U);
}

// A shader that reloads takes all of its new contents: the storage buffers, which a renderer binds again, the properties, which an inspector reads again, and the code and the constants, which the next program runs with.
TEST_F(ShaderTest, TakesTheContentsItReloads) {
    graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small()));
    EXPECT_TRUE(shader.getStorageBuffers().empty());
    EXPECT_TRUE(shader.getProperties().empty());

    Contents fresh = test::ShaderPackages::small();
    addStorage(fresh);
    layout(fresh).storageBuffers[0].name = "records";
    fresh.properties = {{.name = "tint", .color = true}};
    shader.replace(graphics::Shader::parse(test::ShaderPackages::write(fresh)));
    EXPECT_EQ(shader.getStorageBuffers(), std::vector<std::string>{"records"});
    ASSERT_EQ(shader.getProperties().size(), 1U);
    EXPECT_TRUE(shader.getProperties()[0].color);

    test::EngineFixture fixture;
    gpu::NullDevice vulkan(gpu::Language::Spirv);
    core::SerialQueue& preparations = fixture.engine().getGraphics().getPreparations();
    for (const std::size_t bytes : {8U, 12U}) {
        shader.replace(graphics::Shader::parse(test::ShaderPackages::write(withConstants(bytes))));
        const gpu::NullDevice::ProgramRecord& record = vulkan.getProgramRecord(shader.getResource()->getProgram(vulkan, preparations, "sprite_tint_glow").program.get());
        EXPECT_EQ(record.vertexBytes, bytes);
        EXPECT_EQ(record.fragmentBytes, bytes);
        EXPECT_EQ(record.constants, 0b110U);
    }
}

// The shader keeps the bytes of a package that the engine read into memory, so no package of any size is ever copied a second time. Parsing them allocates a small part of the size of the package, while a copy of the bytes would allocate at least the whole package.
TEST_F(ShaderTest, KeepsTheBytesOfAPackageThatItReadsWithoutCopyingThem) {
    std::vector<std::uint8_t> written = writeLargePackage(makeNoise(std::size_t{4} << 20));
    const std::size_t size = written.size();
    io::MemoryPackage package("shaders", {{"haylen-shaders/large.shader", std::move(written)}});

    std::vector<std::uint8_t> bytes = package.read("haylen-shaders/large.shader");
    ASSERT_EQ(bytes.size(), size);

    const test::AllocationTracker tracker;
    const graphics::Shader shader = graphics::Shader::parse(std::move(bytes), "haylen-shaders/large.shader");
    EXPECT_LT(tracker.getTotal(), size / 16);
    EXPECT_TRUE(shader.hasProgram("sprite"));
}

// A package opens through the reader of its file with its header and its index alone, and reads the chunk of a program by range only once its code is asked for, so a package of any size, such as a package of 3D shaders, opens in the memory of its index.
TEST_F(ShaderTest, OpensAPackageByReadingItsIndexAndEachChunkByRange) {
    const std::vector<std::byte> code = makeNoise(std::size_t{4} << 20);
    std::vector<std::uint8_t> written = writeLargePackage(code);
    const std::size_t size = written.size();
    io::MemoryPackage package("shaders", {{"haylen-shaders/large.shader", std::move(written)}});

    graphics::Shader shader;
    {
        const test::AllocationTracker tracker;
        shader = graphics::Shader::open(package.openReader("haylen-shaders/large.shader"), "haylen-shaders/large.shader");
        EXPECT_LT(tracker.getTotal(), size / 16);
    }

    ASSERT_TRUE(shader.hasProgram("sprite"));
    const std::shared_ptr<const graphics::ShaderPackage>& opened = shader.getResource()->package;
    EXPECT_EQ(opened->getDecodedChunkCount(), 0U);

    const std::vector<graphics::ShaderPackage::Source>& sources = opened->getSources();
    const auto port = std::ranges::find(sources, test::ShaderPackages::kPort, &graphics::ShaderPackage::Source::target);
    ASSERT_NE(port, sources.end());
    const graphics::ShaderPackage::SourceBytes read = opened->getSource(static_cast<std::size_t>(port - sources.begin()));
    EXPECT_TRUE(std::ranges::equal(read.code, code));
    EXPECT_EQ(opened->getDecodedChunkCount(), 1U);
}

// A package names its items by views into its index, which it keeps, and gives every list of the index the room that its count says, so opening a package of 3D allocates a few blocks for each reflection, interface and program and none for a name.
TEST_F(ShaderTest, OpensAPackageOfTheEngineWithAFewAllocationsForEachItem) {
    const std::string_view path = "haylen-shaders/water3d.shader";
    io::MemoryPackage package("shaders", {{std::string(path), test::TestFiles::read(test::TestPaths::getShaders() / path)}});
    graphics::Shader shader;
    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        shader = graphics::Shader::open(package.openReader(path), path);
        allocations = tracker.getAllocations();
    }

    const graphics::ShaderPackage& opened = *shader.getResource()->package;
    const std::size_t items = opened.getReflections().size() + opened.getInterfaces().size() + opened.getPrograms().size();
    EXPECT_LE(allocations, kAllocationsPerItem * items);
}

TEST_F(ShaderTest, ReportsAFullShaderPool) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    std::vector<graphics::Shader> shaders;
    std::string error;
    try {
        while (shaders.size() <= static_cast<std::size_t>(gpu::NullDevice::kProgramPoolSize)) {
            shaders.push_back(graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small())));
            static_cast<void>(shaders.back().getProgram(device, "sprite"));
        }
    } catch (const std::runtime_error& failure) {
        error = failure.what();
    }

    EXPECT_EQ(error, "The graphics device has no room for another shader. At most 512 shader programs can exist at once.");

    shaders.clear();
    device.collectGarbage();
}

// Many `.shader` files decode at once on the task pool, and each one starts decoding the code of its programs when it reaches the app, so the device prepares them before the frame after it.
TEST_F(ShaderTest, PreparesTheProgramsOfShaderAssetsThatDecodeAtOnce) {
    constexpr int kFiles = 16;
    constexpr int kPrograms = 40;
    const std::string package = writePortPrograms(kPrograms);
    std::map<std::string, std::string> files;
    for (int file = 0; file < kFiles; ++file) {
        files.emplace(std::format("content/shaders/many-{}.shader", file), package);
    }

    test::EngineFixture fixture(std::move(files), nullptr, portDevice());
    std::vector<graphics::Shader> loaded;
    std::vector<assets::Handle<graphics::Shader>> loads;
    for (int file = 0; file < kFiles; ++file) {
        const assets::Handle<graphics::Shader>& load = loads.emplace_back(fixture.engine().getAssets().loadAsync<graphics::Shader>("shader", std::format("shaders/many-{}.shader", file)));
        // clang-format off
        load.onDone([&loaded](const assets::Handle<graphics::Shader>& done) {
            ASSERT_EQ(done.getError(), nullptr) << done.getError()->what();
            const graphics::Shader& shader = done.get();
            EXPECT_EQ(shader.getResource()->decodes.size(), static_cast<std::size_t>(kPrograms));
            for (const auto& [name, decode] : shader.getResource()->decodes) {
                decode.task.wait();
            }

            loaded.push_back(shader);
        }, {});
        // clang-format on
    }

    ASSERT_TRUE(fixture.frameUntil([&loaded] { return loaded.size() == static_cast<std::size_t>(kFiles); }));
    EXPECT_EQ(getGpu(fixture).getPreparedPrograms(), kFiles * kPrograms);
}

// A reload gives the live shader the programs of the file and prepares them, since every handle draws with it.
TEST_F(ShaderTest, PreparesTheProgramsOfAShaderAssetThatReloads) {
    constexpr int kPrograms = 3;
    const std::string package = writePortPrograms(kPrograms);
    test::EngineFixture fixture({{"content/shaders/many.shader", package}}, nullptr, portDevice());
    assets::Manager& assets = fixture.engine().getAssets();
    const graphics::Shader shader = assets.load<graphics::Shader>("shader", "shaders/many.shader");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return getGpu(fixture).getPreparedPrograms() == kPrograms; }));

    fixture.package().setFile("content/shaders/many.shader", test::TestFiles::bytes(package));
    EXPECT_EQ(assets.reload("shaders/many.shader"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(shader.getResource()->decodes.size(), static_cast<std::size_t>(kPrograms));
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return getGpu(fixture).getPreparedPrograms() == 2 * kPrograms; }));
}

} // namespace haylen::graphics
