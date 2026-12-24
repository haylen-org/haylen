#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "graphics/KtxWriter.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the reading of a large glTF file on the CPU: a skinned grid of a million vertices with normals, tangents, texture coordinates, joints and weights and two million triangles in a GLB file in memory, through each step of the reader, with the pass of the rules of the data on its own, and the reading of its positions. It loads the same file as a `model3d` asset inside an engine on the headless platform, cold from the file, warm from the cache and in the background, whose row times the frames that go on while the model reads and uploads, and loads a large texture whole and streamed. Then it times the mesh tools on a sphere of about a quarter of a million triangles, as an app runs them on the meshes it loads or makes: welding, simplifying, the levels of detail, the order for the GPU, the meshlets, sampling points, and on smaller meshes the subdivision, the convex hull and the unwrap of a lightmap.
class Models3DBenchmark final {
  public:
    static int run() {
        const std::vector<std::uint8_t> file = buildGrid();
        BenchmarkTable::printTitles("Step");
        BenchmarkTable::printValue("File size in MiB", std::format("{:.1f}", static_cast<double>(file.size()) / (1024.0 * 1024.0)));

        BenchmarkTable::measure("Open: container, JSON, shape and links", 10, [&file] { static_cast<void>(gltf::GltfReader3D::open(file, "grid.glb")); });
        // clang-format off
        BenchmarkTable::measure("Open and load the buffers", 10, [&file] {
            gltf::GltfReader3D reader = gltf::GltfReader3D::open(file, "grid.glb");
            reader.loadResources();
        });
        // clang-format on

        // The rules of the data run on a reader that already loaded, so their time stands alone.
        std::vector<double> rules;
        constexpr int kRuns = 10;
        gltf::GltfDocument3D document;
        for (int run = 0; run < kRuns; ++run) {
            gltf::GltfReader3D reader = gltf::GltfReader3D::open(file, "grid.glb");
            reader.loadResources();
            const auto start = std::chrono::steady_clock::now();
            document = reader.finish();
            rules.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        BenchmarkTable::addRow("Rules of the data, one pass over 1M vertices", rules);
        BenchmarkTable::measure("Read the positions as floats", 10, [&document] { static_cast<void>(gltf::AccessorReader3D::readFloats(document, 0)); });
        const bool loaded = measureLoads(file);
        measureMeshTools();
        return loaded ? 0 : 1;
    }

  private:
    static constexpr std::uint32_t kSide = 1000;
    static constexpr int kTextureSide = 2048;
    static constexpr double kFrameSeconds = 1.0 / 60.0;
    static constexpr std::chrono::minutes kLoadBound{1};

    // Loads the file as an app does, and returns false with the reason when a load fails. A cold load reads the file and makes its buffers, a warm one finds the model that a handle still holds, and a load in the background spreads its uploads over frames, whose slowest one is the hitch that a player would feel.
    [[nodiscard]] static bool measureLoads(const std::vector<std::uint8_t>& file) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-models3d-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Model Benchmark", "identifier": "com.haylen.app.modelbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        files.emplace("content/grid.glb", file);
        files.emplace("content/wall.ktx2", buildTexture());
        const auto package = std::make_shared<io::MemoryPackage>("model-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });
        assets::Manager& assets = engine.getAssets();

        // A frame after each load destroys the buffers of the model that went away, outside the time of the row.
        std::vector<double> cold;
        for (int run = 0; run < 5; ++run) {
            {
                const auto start = std::chrono::steady_clock::now();
                const graphics3d::Model3D model = assets.load<graphics3d::Model3D>("model3d", "grid.glb");
                cold.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            }
            engine.frame(kFrameSeconds);
        }

        BenchmarkTable::addRow("Load the model, cold", cold);
        {
            const graphics3d::Model3D held = assets.load<graphics3d::Model3D>("model3d", "grid.glb");
            BenchmarkTable::measure("Load the model, warm", 1000, [&assets] { static_cast<void>(assets.load<graphics3d::Model3D>("model3d", "grid.glb")); });
        }

        engine.frame(kFrameSeconds);
        const assets::Handle<graphics3d::Model3D> loading = assets.loadAsync<graphics3d::Model3D>("model3d", "grid.glb");
        std::vector<double> frames;
        const auto began = std::chrono::steady_clock::now();
        while (loading.getState() == assets::LoadState::Loading && std::chrono::steady_clock::now() - began < kLoadBound) {
            const auto start = std::chrono::steady_clock::now();
            engine.frame(kFrameSeconds);
            frames.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        const bool ready = loading.getState() == assets::LoadState::Ready;
        if (ready) {
            BenchmarkTable::addRow("Frames while the model loads in the background", frames);
            BenchmarkTable::printValue("Slowest of these frames in ms", std::format("{:.2f}", *std::ranges::max_element(frames)));
            BenchmarkTable::printValue("Time of the load in the background in ms", std::format("{:.1f}", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count()));
        } else {
            std::fprintf(stderr, "The model did not load in the background: %s\n", loading.getError() != nullptr ? loading.getError()->what() : "it took longer than a minute.");
        }

        measureTextures(engine);
        measureContours(engine);
        engine.stop();
        return ready;
    }

    // A texture of 2048 by 2048 pixels with every mip level, of a pattern that compresses about as a painted one does.
    [[nodiscard]] static std::vector<std::uint8_t> buildTexture() {
        std::vector<std::vector<std::uint8_t>> levels;
        for (int size = kTextureSide; size > 0; size /= 2) {
            std::vector<std::uint8_t>& level = levels.emplace_back();
            level.reserve(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4);
            for (int pixel = 0; pixel < size * size; ++pixel) {
                const int x = pixel % size;
                const int y = pixel / size;
                level.insert(level.end(), {static_cast<std::uint8_t>(x ^ y), static_cast<std::uint8_t>(x * y / 16), static_cast<std::uint8_t>(x + y), 255});
            }
        }

        return graphics::KtxWriter::write(graphics::KtxWriter::Format::rgba8(true), {.width = kTextureSide, .height = kTextureSide}, levels, graphics::KtxWriter::kFastestCompression);
    }

    // Loads the texture whole and by its levels, each time cold, and plays frames that show the streamed one until its largest level is there.
    static void measureTextures(core::Engine& engine) {
        std::vector<double> levels;
        for (const bool stream : {false, true}) {
            std::vector<double> loads;
            for (int run = 0; run < 5; ++run) {
                {
                    const auto start = std::chrono::steady_clock::now();
                    const graphics::Texture wall = engine.getAssets().load<graphics::Texture>("texture", "wall.ktx2", core::Json{{"stream", stream}});
                    loads.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                    while (wall.getLoadedLevel() > 0 && std::chrono::steady_clock::now() - start < kLoadBound) {
                        engine.getGraphics().requestLevels(wall);
                        engine.frame(kFrameSeconds);
                    }

                    if (stream) {
                        levels.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                    }
                }

                engine.frame(kFrameSeconds);
            }

            BenchmarkTable::addRow(stream ? "Load a texture that streams, cold" : "Load the texture whole, cold", loads);
        }

        BenchmarkTable::addRow("Load it until its largest level shows", levels);
    }

    // Makes a box of about a hundred thousand vertices whose hard edges keep the normals of its contours, with them and without, and a frame after each row destroys its buffers.
    static void measureContours(core::Engine& engine) {
        graphics::Device& device = engine.getGraphics();
        const graphics3d::MeshData3D box = graphics3d::Primitives3D::box({.widthSegments = 128, .heightSegments = 128, .depthSegments = 128});
        BenchmarkTable::printValue("Vertices of the box", std::to_string(box.getVertexCount()));
        BenchmarkTable::measure("Make the mesh of the box with the normals of its contours", 10, [&device, &box] { static_cast<void>(graphics3d::Mesh3D::create(device, box)); });
        engine.frame(kFrameSeconds);
        BenchmarkTable::measure("Make the mesh of the box without them", 10, [&device, &box] { static_cast<void>(graphics3d::Mesh3D::create(device, box, {.contour = false})); });
        engine.frame(kFrameSeconds);
    }

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    static void measureMeshTools() {
        using graphics3d::MeshTools3D;
        using graphics3d::Primitives3D;
        const graphics3d::MeshData3D sphere = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 512, .heightSegments = 256});
        const graphics3d::MeshData3D small = Primitives3D::sphere({.radius = 1.0F, .widthSegments = 96, .heightSegments = 48});
        BenchmarkTable::printValue("Triangles of the sphere", std::to_string(sphere.getIndexCount() / 3));
        BenchmarkTable::printValue("Triangles of the small sphere", std::to_string(small.getIndexCount() / 3));

        BenchmarkTable::measure("Weld the vertices of the sphere", 5, [&sphere] { static_cast<void>(MeshTools3D::weld(sphere, {})); });
        BenchmarkTable::measure("Simplify the sphere to a quarter", 5, [&sphere] { static_cast<void>(MeshTools3D::simplify(sphere, {.ratio = 0.25F, .maxError = 0.01F})); });
        BenchmarkTable::measure("Generate 3 levels of detail of the sphere", 5, [&sphere] { static_cast<void>(MeshTools3D::generateLods(sphere, {.levels = 3})); });
        BenchmarkTable::measure("Order the sphere for the GPU", 5, [&sphere] { static_cast<void>(MeshTools3D::optimize(sphere)); });
        BenchmarkTable::measure("Split the sphere into meshlets", 5, [&sphere] { static_cast<void>(MeshTools3D::buildMeshlets(sphere)); });
        BenchmarkTable::measure("Sample 100000 points on the sphere", 5, [&sphere] { static_cast<void>(MeshTools3D::samplePoints(sphere, {.count = 100000})); });
        BenchmarkTable::measure("Subdivide the small sphere twice by Loop", 5, [&small] { static_cast<void>(MeshTools3D::subdivide(small, MeshTools3D::Subdivision::Loop, 2)); });
        BenchmarkTable::measure("Convex hull of the corners of the sphere", 5, [&sphere] { static_cast<void>(MeshTools3D::convexHull(sphere.positions)); });
        BenchmarkTable::measure("Unwrap a lightmap of the small sphere", 3, [&small] { static_cast<void>(MeshTools3D::unwrap(small, {})); });

        const graphics3d::MeshData3D unwrapped = MeshTools3D::unwrap(small, {.resolution = 512}).mesh;
        std::vector<float> texels(std::size_t{512} * 512 * 4, 0.5F);
        const MeshTools3D::Lightmap lightmap{.width = 512, .height = 512, .texels = texels};
        const std::array quantized{MeshTools3D::InterleavedAttribute{.semantic = graphics3d::MeshData3D::Semantic::Position, .format = graphics3d::MeshData3D::Format::Half}, MeshTools3D::InterleavedAttribute{.semantic = graphics3d::MeshData3D::Semantic::Normal, .format = graphics3d::MeshData3D::Format::Octahedral}, MeshTools3D::InterleavedAttribute{.semantic = graphics3d::MeshData3D::Semantic::Uv0, .format = graphics3d::MeshData3D::Format::Short}};
        BenchmarkTable::measure("Dilate a lightmap of 512 by 512 texels", 5, [&unwrapped, &lightmap] { MeshTools3D::dilateLightmap(unwrapped, lightmap); });
        BenchmarkTable::measure("Stitch the seams of a lightmap of 512 by 512 texels", 5, [&unwrapped, &lightmap] { MeshTools3D::stitchLightmap(unwrapped, lightmap, {}); });
        BenchmarkTable::measure("Quantize the vertices of the sphere", 5, [&sphere, &quantized] { static_cast<void>(MeshTools3D::interleave(sphere, quantized)); });
    }

    template <typename T> static std::uint32_t append(std::vector<std::uint8_t>& binary, const std::vector<T>& values) {
        while (binary.size() % 4 != 0) {
            binary.push_back(0);
        }

        const auto offset = static_cast<std::uint32_t>(binary.size());
        binary.resize(binary.size() + values.size() * sizeof(T));
        std::memcpy(binary.data() + offset, values.data(), values.size() * sizeof(T));
        return offset;
    }

    [[nodiscard]] static std::vector<std::uint8_t> buildGrid() {
        constexpr std::uint32_t kVertices = kSide * kSide;
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> tangents;
        std::vector<float> uvs;
        std::vector<std::uint8_t> joints;
        std::vector<float> weights;
        std::vector<std::uint32_t> indices;
        for (std::uint32_t y = 0; y < kSide; ++y) {
            for (std::uint32_t x = 0; x < kSide; ++x) {
                const float u = static_cast<float>(x) / static_cast<float>(kSide - 1);
                const float v = static_cast<float>(y) / static_cast<float>(kSide - 1);
                positions.insert(positions.end(), {u, 0.0F, v});
                normals.insert(normals.end(), {0.0F, 1.0F, 0.0F});
                tangents.insert(tangents.end(), {1.0F, 0.0F, 0.0F, 1.0F});
                uvs.insert(uvs.end(), {u, v});
                joints.insert(joints.end(), {0, 1, 0, 0});
                weights.insert(weights.end(), {0.75F, 0.25F, 0.0F, 0.0F});
                if (x + 1 < kSide && y + 1 < kSide) {
                    const std::uint32_t corner = y * kSide + x;
                    indices.insert(indices.end(), {corner, corner + kSide, corner + 1, corner + 1, corner + kSide, corner + kSide + 1});
                }
            }
        }

        std::vector<std::uint8_t> binary;
        const std::uint32_t positionAt = append(binary, positions);
        const std::uint32_t normalAt = append(binary, normals);
        const std::uint32_t tangentAt = append(binary, tangents);
        const std::uint32_t uvAt = append(binary, uvs);
        const std::uint32_t jointAt = append(binary, joints);
        const std::uint32_t weightAt = append(binary, weights);
        const std::uint32_t indexAt = append(binary, indices);
        const std::vector<float> matrices{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        const std::uint32_t matrixAt = append(binary, matrices);

        // clang-format off
        const auto view = [](std::uint32_t offset, std::size_t length, int target) {
            core::Json entry = {{"buffer", 0}, {"byteOffset", offset}, {"byteLength", length}};
            if (target != 0) {
                entry["target"] = target;
            }

            return entry;
        };
        // clang-format on
        core::Json document = {
            {"asset", {{"version", "2.0"}}},
            {"buffers", core::Json::array({{{"byteLength", binary.size()}}})},
            {"bufferViews", core::Json::array({view(positionAt, positions.size() * 4, 34962), view(normalAt, normals.size() * 4, 34962), view(tangentAt, tangents.size() * 4, 34962), view(uvAt, uvs.size() * 4, 34962), view(jointAt, joints.size(), 34962), view(weightAt, weights.size() * 4, 34962), view(indexAt, indices.size() * 4, 34963), view(matrixAt, matrices.size() * 4, 0)})},
            {"accessors", core::Json::array({
                              {{"bufferView", 0}, {"componentType", 5126}, {"count", kVertices}, {"type", "VEC3"}, {"min", {0, 0, 0}}, {"max", {1, 0, 1}}},
                              {{"bufferView", 1}, {"componentType", 5126}, {"count", kVertices}, {"type", "VEC3"}},
                              {{"bufferView", 2}, {"componentType", 5126}, {"count", kVertices}, {"type", "VEC4"}},
                              {{"bufferView", 3}, {"componentType", 5126}, {"count", kVertices}, {"type", "VEC2"}},
                              {{"bufferView", 4}, {"componentType", 5121}, {"count", kVertices}, {"type", "VEC4"}},
                              {{"bufferView", 5}, {"componentType", 5126}, {"count", kVertices}, {"type", "VEC4"}},
                              {{"bufferView", 6}, {"componentType", 5125}, {"count", indices.size()}, {"type", "SCALAR"}},
                              {{"bufferView", 7}, {"componentType", 5126}, {"count", 2}, {"type", "MAT4"}},
                          })},
            {"meshes", core::Json::array({{{"primitives", core::Json::array({{{"attributes", {{"POSITION", 0}, {"NORMAL", 1}, {"TANGENT", 2}, {"TEXCOORD_0", 3}, {"JOINTS_0", 4}, {"WEIGHTS_0", 5}}}, {"indices", 6}}})}}})},
            {"skins", core::Json::array({{{"joints", {1, 2}}, {"inverseBindMatrices", 7}}})},
            {"nodes", core::Json::array({{{"mesh", 0}, {"skin", 0}, {"children", {1}}}, {{"children", {2}}}, core::Json::object()})},
            {"scenes", core::Json::array({{{"nodes", {0}}}})},
        };

        std::string json = document.dump();
        while (json.size() % 4 != 0) {
            json.push_back(' ');
        }

        while (binary.size() % 4 != 0) {
            binary.push_back(0);
        }

        std::vector<std::uint8_t> file;
        for (const std::uint32_t word : {0x46546C67U, 2U, static_cast<std::uint32_t>(28 + json.size() + binary.size()), static_cast<std::uint32_t>(json.size()), 0x4E4F534AU}) {
            appendWord(file, word);
        }

        file.insert(file.end(), json.begin(), json.end());
        appendWord(file, static_cast<std::uint32_t>(binary.size()));
        appendWord(file, 0x004E4942U);
        file.insert(file.end(), binary.begin(), binary.end());
        return file;
    }

    static void appendWord(std::vector<std::uint8_t>& file, std::uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8) {
            file.push_back(static_cast<std::uint8_t>(value >> shift));
        }
    }
};

int BenchmarkProgram::run(int, char**) {
    return Models3DBenchmark::run();
}

} // namespace haylen::bench
