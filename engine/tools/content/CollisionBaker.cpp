#include "content/CollisionBaker.hpp"

#include <VHACD.h>

#include <algorithm>
#include <bit>
#include <format>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/gltf/GlbContainer.hpp"
#include "3d/physics/GltfGeometry3D.hpp"
#include "core/Base64.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::content {

std::vector<CollisionBaker::Split> CollisionBaker::bake(const std::filesystem::path& app, std::string_view model, std::string_view output, const Options& options) {
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app);
    const gltf::Document document = gltf::Reader::read(*package, model);
    const Parser::Description description = Parser(document).parse();
    const std::vector<std::size_t> targets = findTargets(document, description);
    if (targets.empty()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" has no collider of a triangle mesh in a body that moves by itself, so it has nothing to bake.", document.file));
    }

    const std::vector<std::uint8_t> original = package->readAsset(model);
    const bool glb = gltf::GlbContainer::isGlb(original);
    const std::size_t jsonStart = glb ? gltf::GlbContainer::kHeaderSize + gltf::GlbContainer::kChunkHeaderSize : 0;
    const std::size_t jsonEnd = glb ? jsonStart + getJsonLength(original) : original.size();
    core::Json json = core::Json::parse(original.begin() + static_cast<std::ptrdiff_t>(jsonStart), original.begin() + static_cast<std::ptrdiff_t>(jsonEnd));
    std::vector<std::uint8_t> points;
    std::vector<Split> splits;
    for (const std::size_t node : targets) {
        const std::size_t mesh = *description.nodes[node]->collider->geometry.mesh;
        const std::vector<Hull> hulls = decompose(document, node, mesh, options);
        writeHulls(json, node, hulls, points);
        splits.push_back({.node = node, .hulls = hulls.size()});
    }

    addBuffer(json, points);
    const std::vector<std::uint8_t> baked = pack(original, json, glb);
    const std::filesystem::path target = app / "content" / std::filesystem::path(output);
    const std::filesystem::path temporary = target.parent_path() / (target.filename().string() + ".baking");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(baked.data()), static_cast<std::streamsize>(baked.size()));
        if (!file) {
            throw std::runtime_error(std::format("The baked glTF file \"{}\" could not be written.", output));
        }
    }

    std::filesystem::rename(temporary, target);
    return splits;
}

// A collider bakes when its geometry is the triangle mesh of a mesh and its node moves with a body of a motion that is not kinematic, itself or its nearest parent with a motion.
std::vector<std::size_t> CollisionBaker::findTargets(const gltf::Document& document, const Parser::Description& description) {
    std::vector<std::size_t> targets;
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[node];
        if (!physics || !physics->collider || !physics->collider->geometry.mesh || physics->collider->geometry.convexHull) {
            continue;
        }

        std::optional<std::size_t> mover = node;
        while (mover && !(description.nodes[*mover] && description.nodes[*mover]->motion)) {
            mover = document.nodes[*mover].parent;
        }

        if (mover && !description.nodes[*mover]->motion->kinematic) {
            targets.push_back(node);
        }
    }

    return targets;
}

// The hulls keep the space of the mesh, which the node scales as it scaled the mesh, and each hull passes the checks that the physics makes of a hull.
std::vector<CollisionBaker::Hull> CollisionBaker::decompose(const gltf::Document& document, std::size_t node, std::size_t mesh, const Options& options) {
    const gltf::Node& owner = document.nodes[node];
    const std::vector<float>& own = owner.weights.empty() ? document.meshes[mesh].weights : owner.weights;
    const physics3d::GltfGeometry3D::Source source{.mesh = mesh, .weights = owner.mesh == mesh ? own : document.meshes[mesh].weights, .scale = {1.0F, 1.0F, 1.0F}, .subject = std::format("mesh {}", mesh)};
    const physics3d::GltfGeometry3D::Surface surface = physics3d::GltfGeometry3D::readTriangles(document, source);
    std::vector<float> positions;
    positions.reserve(surface.positions.size() * 3);
    for (const math::Vec3 position : surface.positions) {
        positions.insert(positions.end(), {position.x, position.y, position.z});
    }

    // V-HACD runs on this thread alone: its threaded mode numbers its regions with a static counter that its threads share without a lock, and one thread makes the same hulls of the same mesh in every bake.
    VHACD::IVHACD::Parameters parameters;
    parameters.m_asyncACD = false;
    parameters.m_maxConvexHulls = options.maxHulls;
    parameters.m_resolution = options.resolution;
    parameters.m_maxNumVerticesPerCH = options.maxVertices;
    const std::unique_ptr<VHACD::IVHACD, void (*)(VHACD::IVHACD*)> splitter(VHACD::CreateVHACD(), [](VHACD::IVHACD* each) { each->Release(); });
    const auto vertexCount = static_cast<std::uint32_t>(surface.positions.size());
    const auto triangleCount = static_cast<std::uint32_t>(surface.indices.size() / 3);
    if (!splitter->Compute(positions.data(), vertexCount, surface.indices.data(), triangleCount, parameters)) {
        throw std::invalid_argument(std::format("The collider of the node {} of the glTF file \"{}\" has a mesh that V-HACD could not split into convex hulls. Close the holes of the mesh, or raise the resolution.", node, document.file));
    }

    std::vector<Hull> hulls(splitter->GetNConvexHulls());
    for (std::uint32_t index = 0; index < hulls.size(); ++index) {
        VHACD::IVHACD::ConvexHull hull;
        splitter->GetConvexHull(index, hull);
        for (const VHACD::Vertex& corner : hull.m_points) {
            hulls[index].push_back({static_cast<float>(corner.mX), static_cast<float>(corner.mY), static_cast<float>(corner.mZ)});
        }

        try {
            physics3d::CollisionShape3D::Settings{.geometry = physics3d::CollisionShape3D::ConvexHull{.points = hulls[index]}}.validate("");
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::format("The hull {} of the collider of the node {} of the glTF file \"{}\" is one the physics does not take: {} Raise the resolution or lower the most hulls.", index, node, document.file, error.what()));
        }
    }

    return hulls;
}

// Each hull is a mesh of its points and a child of the node whose collider is the hull of that mesh, with the material and the filter of the collider that the node gives up.
void CollisionBaker::writeHulls(core::Json& json, std::size_t node, const std::vector<Hull>& hulls, std::vector<std::uint8_t>& points) {
    core::Json& owner = json["nodes"][node];
    core::Json& physics = owner["extensions"][Parser::kRigidBodies];
    const core::Json collider = physics["collider"];
    physics.erase("collider");
    if (physics.empty()) {
        owner["extensions"].erase(Parser::kRigidBodies);
    }

    if (owner["extensions"].empty()) {
        owner.erase("extensions");
    }

    const std::string name = owner.value("name", std::format("Node {}", node));
    for (std::size_t index = 0; index < hulls.size(); ++index) {
        const Hull& hull = hulls[index];
        math::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        math::Vec3 high{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
        const std::size_t offset = points.size();
        for (const math::Vec3 corner : hull) {
            low = {std::min(low.x, corner.x), std::min(low.y, corner.y), std::min(low.z, corner.z)};
            high = {std::max(high.x, corner.x), std::max(high.y, corner.y), std::max(high.z, corner.z)};
            for (const float value : {corner.x, corner.y, corner.z}) {
                appendWord(points, std::bit_cast<std::uint32_t>(value));
            }
        }

        const std::size_t view = json["bufferViews"].size();
        json["bufferViews"].push_back({{"buffer", json.value("buffers", core::Json::array()).size()}, {"byteOffset", offset}, {"byteLength", hull.size() * 12}});
        const std::size_t accessor = json["accessors"].size();
        json["accessors"].push_back({{"bufferView", view}, {"componentType", 5126}, {"count", hull.size()}, {"type", "VEC3"}, {"min", {low.x, low.y, low.z}}, {"max", {high.x, high.y, high.z}}});
        const std::size_t mesh = json["meshes"].size();
        json["meshes"].push_back({{"name", std::format("{} hull {}", name, index)}, {"primitives", {{{"attributes", {{"POSITION", accessor}}}, {"mode", 0}}}}});
        core::Json part = collider;
        part["geometry"] = {{"mesh", mesh}, {"convexHull", true}};
        const std::size_t child = json["nodes"].size();
        json["nodes"].push_back({{"name", std::format("{} hull {}", name, index)}, {"extensions", {{Parser::kRigidBodies, {{"collider", part}}}}}});
        json["nodes"][node]["children"].push_back(child);
    }
}

void CollisionBaker::addBuffer(core::Json& json, const std::vector<std::uint8_t>& points) {
    json["buffers"].push_back({{"byteLength", points.size()}, {"uri", "data:application/octet-stream;base64," + core::Base64::encode(points)}});
}

// A GLB file keeps its binary chunk after the new JSON chunk, which spaces pad to four bytes, and a `.gltf` file is the JSON alone.
std::vector<std::uint8_t> CollisionBaker::pack(const std::vector<std::uint8_t>& original, const core::Json& json, bool glb) {
    std::string text = glb ? json.dump() : json.dump(2) + "\n";
    if (!glb) {
        return {text.begin(), text.end()};
    }

    text.append((4 - text.size() % 4) % 4, ' ');
    const std::size_t jsonEnd = gltf::GlbContainer::kHeaderSize + gltf::GlbContainer::kChunkHeaderSize + getJsonLength(original);
    const std::vector<std::uint8_t> rest(original.begin() + static_cast<std::ptrdiff_t>(jsonEnd), original.end());
    std::vector<std::uint8_t> bytes;
    appendWord(bytes, gltf::GlbContainer::kMagic);
    appendWord(bytes, gltf::GlbContainer::kVersion);
    appendWord(bytes, static_cast<std::uint32_t>(gltf::GlbContainer::kHeaderSize + gltf::GlbContainer::kChunkHeaderSize + text.size() + rest.size()));
    appendWord(bytes, static_cast<std::uint32_t>(text.size()));
    appendWord(bytes, gltf::GlbContainer::kJsonChunk);
    bytes.insert(bytes.end(), text.begin(), text.end());
    bytes.insert(bytes.end(), rest.begin(), rest.end());
    return bytes;
}

// The reader checked the container of the file, so its JSON chunk is where the header of the chunk says.
std::size_t CollisionBaker::getJsonLength(const std::vector<std::uint8_t>& glb) {
    const std::size_t at = gltf::GlbContainer::kHeaderSize;
    return static_cast<std::size_t>(glb[at]) | (static_cast<std::size_t>(glb[at + 1]) << 8U) | (static_cast<std::size_t>(glb[at + 2]) << 16U) | (static_cast<std::size_t>(glb[at + 3]) << 24U);
}

void CollisionBaker::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace haylen::content
