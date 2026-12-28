#include "model/LevelAppender.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <utility>

#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/core/Json.hpp"
#include "model/GltfFileWriter.hpp"
#include "model/GltfRepacker.hpp"
#include "model/LevelBuilder.hpp"
#include "model/MeshRepacker.hpp"
#include "model/OutputFile.hpp"
#include "model/SkinPoses.hpp"

namespace haylen::tools::model {

std::vector<LevelAppender::Mesh> LevelAppender::append(const io::Package& package, std::string_view model, const std::filesystem::path& output) {
    GltfFileWriter writer(package, model);
    core::Json& json = writer.getJson();
    std::vector<Mesh> meshes;
    if (needsTheApp(json)) {
        OutputFile::write(output, package.readAsset(model));
        return meshes;
    }

    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(package, model);
    bool gained = false;
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        Mesh& result = meshes.emplace_back(Mesh{.mesh = mesh, .vertices = 0, .triangles = {}, .kept = findReason(document, mesh)});
        if (!result.kept.empty()) {
            continue;
        }

        const Vertices vertices = read(document, mesh);
        const std::vector<LevelBuilder::Level> levels = LevelBuilder::build(vertices.data, SkinPoses(document, mesh).bend(vertices.data));
        result.vertices = vertices.data.positions.size();
        result.triangles.push_back(vertices.data.getIndexCount() / 3);
        if (levels.empty()) {
            continue;
        }

        gained = true;
        const core::Json original = json["meshes"][mesh];
        core::Json coverages = core::Json::array();
        core::Json errors = core::Json::array();
        std::vector<std::size_t> made;
        for (const LevelBuilder::Level& level : levels) {
            core::Json lower{{"name", std::format("{} LOD {}", original.value("name", std::format("Mesh {}", mesh)), made.size() + 1)}, {"primitives", core::Json::array()}};
            if (original.contains("weights")) {
                lower["weights"] = original["weights"];
            }

            std::size_t triangles = 0;
            for (std::size_t part = 0; part < level.parts.size(); ++part) {
                if (level.parts[part].empty()) {
                    continue;
                }

                std::vector<std::uint32_t> corners = level.parts[part];
                std::ranges::for_each(corners, [first = vertices.firsts[part]](std::uint32_t& corner) { corner -= static_cast<std::uint32_t>(first); });
                core::Json primitive = original["primitives"][part];
                primitive["indices"] = writer.addIndices(corners, vertices.counts[part]);
                lower["primitives"].push_back(std::move(primitive));
                triangles += corners.size() / 3;
            }

            result.triangles.push_back(triangles);
            coverages.push_back(level.screenSize * level.screenSize);
            errors.push_back(level.error);
            made.push_back(json["meshes"].size());
            json["meshes"].push_back(std::move(lower));
        }

        for (std::size_t node = 0; node < document.nodes.size(); ++node) {
            if (document.nodes[node].mesh != mesh) {
                continue;
            }

            core::Json ids = core::Json::array();
            for (const std::size_t level : made) {
                core::Json lower{{"name", json["meshes"][level]["name"]}, {"mesh", level}};
                for (const char* const key : {"skin", "weights"}) {
                    if (json["nodes"][node].contains(key)) {
                        lower[key] = json["nodes"][node][key];
                    }
                }
                ids.push_back(json["nodes"].size());
                json["nodes"].push_back(std::move(lower));
            }

            core::Json& owner = json["nodes"][node];
            owner["extensions"]["MSFT_lod"] = {{"ids", std::move(ids)}};
            owner["extensions"]["HAYLEN_lod_errors"] = {{"errors", errors}};
            owner["extras"]["MSFT_screencoverage"] = coverages;
        }
    }

    if (!gained) {
        OutputFile::write(output, package.readAsset(model));
        return meshes;
    }

    GltfRepacker::nameScene(json, document);
    GltfRepacker::markExtension(json, "MSFT_lod", false);
    GltfRepacker::markExtension(json, "HAYLEN_lod_errors", false);
    writer.write(output);
    return meshes;
}

bool LevelAppender::needsTheApp(const core::Json& json) {
    const auto required = json.find("extensionsRequired");
    if (required == json.end() || !required->is_array()) {
        return false;
    }

    return std::ranges::any_of(*required, [](const core::Json& name) { return name.is_string() && std::ranges::find(gltf::GltfReader3D::kSupportedExtensions, name.get_ref<const std::string&>()) == gltf::GltfReader3D::kSupportedExtensions.end(); });
}

bool LevelAppender::hasLevels(const gltf::GltfDocument3D& document, std::size_t mesh) {
    std::set<std::size_t> levels;
    for (const gltf::GltfNode3D& node : document.nodes) {
        levels.insert(node.lods.begin(), node.lods.end());
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (document.nodes[node].mesh == mesh && (!document.nodes[node].lods.empty() || levels.contains(node))) {
            return true;
        }
    }
    return false;
}

std::string LevelAppender::findReason(const gltf::GltfDocument3D& document, std::size_t mesh) {
    using Primitive = gltf::GltfMesh3D::Primitive;
    if (hasLevels(document, mesh)) {
        return "it has levels of detail of its own";
    }
    for (const Primitive& primitive : document.meshes[mesh].primitives) {
        if (primitive.draco) {
            return "Draco holds its vertices, which other triangles cannot name";
        }
        if (primitive.mode != Primitive::Mode::Triangles) {
            return "it draws something else than a list of triangles";
        }
    }
    if (std::ranges::any_of(document.nodes, [mesh](const gltf::GltfNode3D& node) { return node.mesh == mesh && !node.extras.is_object() && !node.extras.is_null(); })) {
        return "the extras of a node of it are no object, which the levels need a place in";
    }

    return MeshRepacker::findReason(document, mesh);
}

LevelAppender::Vertices LevelAppender::read(const gltf::GltfDocument3D& document, std::size_t mesh) {
    Vertices vertices;
    graphics3d::MeshData3D& data = vertices.data;
    // clang-format off
    const auto append = [&document](const std::optional<std::size_t> accessor, auto& values) {
        using Value = std::ranges::range_value_t<decltype(values)>;
        if (!accessor) {
            return;
        }

        const std::vector<float> read = gltf::AccessorReader3D::readFloats(document, *accessor);
        constexpr std::size_t kNumbers = sizeof(Value) / sizeof(float);
        const std::size_t count = document.accessors[*accessor].count;
        const std::size_t given = count == 0 ? 0 : read.size() / count;
        for (std::size_t element = 0; element < count; ++element) {
            std::array<float, kNumbers> numbers{};
            numbers.fill(1.0F);
            std::copy_n(read.begin() + static_cast<std::ptrdiff_t>(element * given), std::min(given, kNumbers), numbers.begin());
            values.push_back(std::bit_cast<Value>(numbers));
        }
    };
    // clang-format on
    for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes[mesh].primitives) {
        const std::size_t first = data.positions.size();
        append(primitive.findAttribute("POSITION"), data.positions);
        append(primitive.findAttribute("NORMAL"), data.normals);
        append(primitive.findAttribute("TANGENT"), data.tangents);
        append(primitive.findAttribute("TEXCOORD_0"), data.uv0);
        append(primitive.findAttribute("TEXCOORD_1"), data.uv1);
        append(primitive.findAttribute("COLOR_0"), data.colors);
        append(primitive.findAttribute("WEIGHTS_0"), data.weights);
        if (const std::optional<std::size_t> joints = primitive.findAttribute("JOINTS_0")) {
            const std::vector<std::uint32_t> read = gltf::AccessorReader3D::readUnsigned(document, *joints);
            for (std::size_t vertex = 0; vertex + 3 < read.size(); vertex += 4) {
                data.joints.push_back({static_cast<std::uint16_t>(read[vertex]), static_cast<std::uint16_t>(read[vertex + 1]), static_cast<std::uint16_t>(read[vertex + 2]), static_cast<std::uint16_t>(read[vertex + 3])});
            }
        }

        data.morphTargets.resize(std::max(data.morphTargets.size(), primitive.targets.size()));
        for (std::size_t target = 0; target < primitive.targets.size(); ++target) {
            append(gltf::GltfMesh3D::Attribute::find(primitive.targets[target], "POSITION"), data.morphTargets[target].positions);
        }

        const std::size_t count = data.positions.size() - first;
        const auto start = static_cast<std::uint32_t>(data.indices.size());
        if (primitive.indices) {
            for (const std::uint32_t corner : gltf::AccessorReader3D::readUnsigned(document, *primitive.indices)) {
                data.indices.push_back(static_cast<std::uint32_t>(first) + corner);
            }
        } else {
            for (std::size_t corner = 0; corner < count; ++corner) {
                data.indices.push_back(static_cast<std::uint32_t>(first + corner));
            }
        }

        // The submeshes keep the order of the primitives, whose materials the file names itself.
        data.submeshes.push_back({start, static_cast<std::uint32_t>(data.indices.size()) - start, static_cast<std::uint32_t>(data.submeshes.size())});
        vertices.firsts.push_back(first);
        vertices.counts.push_back(count);
    }

    return vertices;
}

} // namespace haylen::tools::model
