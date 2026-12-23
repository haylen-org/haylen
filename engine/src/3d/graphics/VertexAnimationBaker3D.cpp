#include "haylen/3d/graphics/VertexAnimationBaker3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Skin3D.hpp"

namespace haylen::graphics3d {

VertexAnimationData3D VertexAnimationBaker3D::bake(const ModelData3D& model, const Options& options) {
    return VertexAnimationBaker3D(model, options).run();
}

VertexAnimationBaker3D::VertexAnimationBaker3D(const ModelData3D& source, const Options& settings) : model(source), options(settings), states(source.nodes.size()) {
    if (!std::isfinite(options.framesPerSecond) || options.framesPerSecond <= 0.0F) {
        throw std::invalid_argument("A vertex animation bakes at a finite number of frames per second above 0.");
    }
    if (model.skeleton) {
        pose.emplace(model.skeleton);
    }
}

VertexAnimationData3D VertexAnimationBaker3D::run() {
    rest();
    if (options.node.empty()) {
        for (const std::size_t root : model.scenes.at(model.scene).roots) {
            collectParts(root);
        }
    } else {
        const auto found = std::ranges::find(model.nodes, options.node, &ModelData3D::Node::name);
        if (found == model.nodes.end()) {
            throw std::invalid_argument(std::format("The model \"{}\" has no node named \"{}\".", model.file, options.node));
        }

        const auto node = static_cast<std::size_t>(found - model.nodes.begin());
        origin = states[node].matrix.getTranslation();
        collectParts(node);
    }
    if (parts.empty()) {
        throw std::invalid_argument(options.node.empty() ? std::format("The model \"{}\" shows no mesh to bake.", model.file) : std::format("The node \"{}\" of the model \"{}\" holds no mesh to bake.", options.node, model.file));
    }

    // The frames are counted before the first one bakes, so clips that do not fit fail at once.
    const std::vector<std::shared_ptr<const animation3d::Clip3D>> clips = pickClips();
    std::size_t vertices = 0;
    for (const Part& part : parts) {
        vertices += model.meshes[part.mesh].data.getVertexCount();
    }

    std::size_t frames = 0;
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : clips) {
        frames += countFrames(*clip, std::ranges::find(options.heldClips, clip->getName()) == options.heldClips.end());
        VertexAnimationData3D::checkSize(frames, vertices, options.tangents);
    }

    std::vector<VertexAnimationData3D::Sequence> sequences;
    sequences.reserve(clips.size());
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : clips) {
        sequences.push_back(bakeClip(clip));
    }

    if (options.lods) {
        joined = MeshTools3D::generateLods(*joined, *options.lods);
    }

    return VertexAnimationData3D::fromFrames(*joined, sequences, std::move(materials));
}

void VertexAnimationBaker3D::collectParts(std::size_t node) {
    const ModelData3D::Node& source = model.nodes[node];
    // A mesh of splats alone has no triangles to move.
    if (source.mesh && model.meshes[*source.mesh].data.getVertexCount() > 0) {
        if (source.copies.empty()) {
            parts.push_back({.node = node, .mesh = *source.mesh});
        }
        for (const math::Mat4& copy : source.copies) {
            parts.push_back({.node = node, .mesh = *source.mesh, .copy = copy});
        }
    }

    for (const std::size_t child : source.children) {
        collectParts(child);
    }
}

std::vector<std::shared_ptr<const animation3d::Clip3D>> VertexAnimationBaker3D::pickClips() const {
    // clang-format off
    const auto find = [this](const std::string& name) {
        const auto found = std::ranges::find_if(model.clips, [&name](const std::shared_ptr<const animation3d::Clip3D>& clip) { return clip->getName() == name; });
        if (found == model.clips.end()) {
            throw std::invalid_argument(std::format("The model \"{}\" has no clip named \"{}\".", model.file, name));
        }
        return *found;
    };
    // clang-format on

    if (model.clips.empty()) {
        throw std::invalid_argument(std::format("The model \"{}\" has no clips to bake.", model.file));
    }
    for (const std::string& name : options.heldClips) {
        static_cast<void>(find(name));
    }
    if (options.clips.empty()) {
        return model.clips;
    }

    std::vector<std::shared_ptr<const animation3d::Clip3D>> picked;
    picked.reserve(options.clips.size());
    for (const std::string& name : options.clips) {
        picked.push_back(find(name));
    }

    return picked;
}

// A clip that loops leaves out the frame at its end, which repeats its first one, and another clip keeps it.
std::size_t VertexAnimationBaker3D::countFrames(const animation3d::Clip3D& clip, bool loop) const {
    const double steps = std::max(std::round(static_cast<double>(clip.getDuration()) * static_cast<double>(options.framesPerSecond)), 0.0);
    const std::size_t whole = static_cast<std::size_t>(std::min(steps, static_cast<double>(VertexAnimationData3D::kMaxTexels)));
    if (loop) {
        return std::max<std::size_t>(whole, 1);
    }

    return clip.getDuration() > 0.0F ? std::max<std::size_t>(whole, 1) + 1 : 1;
}

VertexAnimationData3D::Sequence VertexAnimationBaker3D::bakeClip(const std::shared_ptr<const animation3d::Clip3D>& clip) {
    const bool loop = std::ranges::find(options.heldClips, clip->getName()) == options.heldClips.end();
    const std::size_t frames = countFrames(*clip, loop);
    const std::size_t steps = loop ? frames : frames - 1;
    const float duration = clip->getDuration();

    // The rate follows the whole number of frames, so the clip keeps its duration.
    VertexAnimationData3D::Sequence sequence{.name = clip->getName(), .framesPerSecond = duration > 0.0F ? static_cast<float>(steps) / duration : options.framesPerSecond, .loop = loop};
    sequence.frames.reserve(frames);

    const std::vector<NodeTrack> tracks = bindTracks(*clip);
    std::vector<float> values(clip->getValueCount());
    std::vector<std::size_t> cursors(clip->getTracks().size());
    std::optional<animation3d::PoseSampler3D> sampler;
    std::vector<std::size_t> boneCursors;
    if (pose) {
        sampler.emplace(clip, model.skeleton);
        boneCursors.resize(sampler->getBoundTrackCount());
    }

    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float time = steps > 0 ? duration * static_cast<float>(frame) / static_cast<float>(steps) : 0.0F;
        rest();
        clip->sample(time, values, cursors);
        move(tracks, values);
        if (pose) {
            sampler->sample(time, pose->getLocalTransforms(), boneCursors);
            pose->computeModelMatrices();
        }

        MeshData3D mesh = join();
        sequence.frames.push_back(VertexAnimationData3D::Frame::fromMesh(mesh));
        if (!joined) {
            joinSlots(mesh);
            joined = std::move(mesh);
        }
    }

    return sequence;
}

std::vector<VertexAnimationBaker3D::NodeTrack> VertexAnimationBaker3D::bindTracks(const animation3d::Clip3D& clip) const {
    using Kind = NodeTrack::Kind;
    using Type = animation3d::Track3D::Type;
    struct Property {
        std::string_view name;
        Type type;
        Kind kind;
    };
    static constexpr std::array<Property, 5> kProperties{{{"position", Type::Vec3, Kind::Position}, {"rotation", Type::Quat, Kind::Rotation}, {"scale", Type::Vec3, Kind::Scale}, {"weights", Type::Weights, Kind::Weights}, {"visible", Type::Boolean, Kind::Visible}}};

    std::vector<NodeTrack> bound;
    for (std::size_t index = 0; index < clip.getTracks().size(); ++index) {
        const animation3d::Track3D& track = clip.getTracks()[index];
        const auto property = std::ranges::find(kProperties, track.getProperty(), &Property::name);
        const auto node = std::ranges::find(model.nodes, track.getTarget(), &ModelData3D::Node::name);
        if (property != kProperties.end() && property->type == track.getType() && node != model.nodes.end()) {
            bound.push_back({.node = static_cast<std::size_t>(node - model.nodes.begin()), .kind = property->kind, .offset = clip.getValueOffset(index), .count = track.getComponentCount()});
        }
    }

    return bound;
}

void VertexAnimationBaker3D::rest() {
    for (std::size_t index = 0; index < states.size(); ++index) {
        const ModelData3D::Node& node = model.nodes[index];
        NodeState& state = states[index];
        state.transform = node.transform;
        state.visible = node.visible;
        state.weights = node.weights;
        if (state.weights.empty() && node.mesh) {
            state.weights = model.meshes[*node.mesh].weights;
        }
    }

    placeAll();
    if (pose) {
        pose->setRest();
        pose->computeModelMatrices();
    }
}

void VertexAnimationBaker3D::move(std::span<const NodeTrack> tracks, std::span<const float> values) {
    for (const NodeTrack& track : tracks) {
        const std::span<const float> value = values.subspan(track.offset, track.count);
        NodeState& state = states[track.node];
        switch (track.kind) {
        case NodeTrack::Kind::Position:
            state.transform.position = {value[0], value[1], value[2]};
            break;
        case NodeTrack::Kind::Rotation:
            state.transform.rotation = {value[0], value[1], value[2], value[3]};
            break;
        case NodeTrack::Kind::Scale:
            state.transform.scale = {value[0], value[1], value[2]};
            break;
        case NodeTrack::Kind::Weights:
            state.weights.assign(value.begin(), value.end());
            break;
        case NodeTrack::Kind::Visible:
            state.visible = value[0] > 0.5F;
            break;
        }
    }

    placeAll();
}

// The nodes of every scene take their place, since the node that bakes may stand outside the scene that the file shows.
void VertexAnimationBaker3D::placeAll() {
    for (std::size_t node = 0; node < model.nodes.size(); ++node) {
        if (!model.nodes[node].parent) {
            place(node, math::Mat4::identity(), true);
        }
    }
}

void VertexAnimationBaker3D::place(std::size_t node, const math::Mat4& parent, bool shown) {
    NodeState& state = states[node];
    state.matrix = parent * state.transform.toMatrix();
    state.shown = shown && state.visible;
    for (const std::size_t child : model.nodes[node].children) {
        place(child, state.matrix, state.shown);
    }
}

// A mesh of a skin stands where its joints carry it, whatever its node does. A part that the clip hides shrinks to one point, whose triangles draw nothing.
MeshData3D VertexAnimationBaker3D::join() const {
    std::vector<MeshData3D> meshes;
    std::vector<math::Mat4> transforms;
    meshes.reserve(parts.size());
    transforms.reserve(parts.size());
    const math::Mat4 toOrigin = math::Mat4::compose(-origin, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    for (const Part& part : parts) {
        const NodeState& state = states[part.node];
        const bool skinned = model.nodes[part.node].skin.has_value();
        const math::Mat4 matrix = skinned ? math::Mat4::identity() : state.matrix;
        meshes.push_back(posePart(part));
        transforms.push_back(toOrigin * (part.copy ? matrix * *part.copy : matrix));
    }

    MeshData3D result = MeshTools3D::merge(meshes, transforms);
    std::size_t first = 0;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const std::size_t count = meshes[index].getVertexCount();
        if (!states[parts[index].node].shown) {
            const auto begin = result.positions.begin() + static_cast<std::ptrdiff_t>(first);
            std::fill_n(begin, count, states[parts[index].node].matrix.getTranslation() - origin);
        }

        first += count;
    }

    return result;
}

MeshData3D VertexAnimationBaker3D::posePart(const Part& part) const {
    const ModelData3D::Mesh& mesh = model.meshes[part.mesh];
    const MeshData3D& source = mesh.data;
    const std::optional<std::size_t> skin = model.nodes[part.node].skin;
    std::vector<math::Mat4> palette;
    if (skin) {
        const animation3d::Skin3D& bound = *model.skins[*skin];
        const std::size_t joints = bound.getJointCount();

        // The weights beside a mesh count the joints of the largest skin that bends it.
        palette.resize(mesh.skinWeights ? std::max(joints, mesh.skinWeights->getJointCount()) : joints);
        bound.computePalette(*pose, std::span(palette).first(joints));
    }

    // A node that gives fewer weights than its mesh has targets leaves the others at zero.
    std::vector<float> weights = states[part.node].weights;
    weights.resize(source.morphTargets.size());
    MeshData3D posed = skin && mesh.skinWeights ? MeshTools3D::pose(source, weights, *mesh.skinWeights, palette) : MeshTools3D::pose(source, weights, palette);
    posed.lods.clear();
    if (!options.tangents) {
        posed.tangents.clear();
    }

    return posed;
}

void VertexAnimationBaker3D::joinSlots(MeshData3D& mesh) {
    // The slots of the joined mesh are those of the meshes of the parts, one after another.
    std::vector<std::optional<std::size_t>> slots;
    for (const Part& part : parts) {
        const ModelData3D::Mesh& source = model.meshes[part.mesh];
        std::size_t count = 0;
        for (const MeshData3D::Submesh& submesh : source.data.getSubmeshes()) {
            count = std::max(count, static_cast<std::size_t>(submesh.material) + 1);
        }
        for (std::size_t slot = 0; slot < count; ++slot) {
            slots.push_back(slot < source.materials.size() ? source.materials[slot] : std::nullopt);
        }
    }

    std::vector<std::uint32_t> indices;
    std::vector<MeshData3D::Submesh> submeshes;
    indices.reserve(mesh.indices.size());
    for (const MeshData3D::Submesh& submesh : mesh.submeshes) {
        if (std::ranges::find(materials, slots.at(submesh.material)) == materials.end()) {
            materials.push_back(slots.at(submesh.material));
        }
    }
    for (std::size_t slot = 0; slot < materials.size(); ++slot) {
        const auto first = static_cast<std::uint32_t>(indices.size());
        for (const MeshData3D::Submesh& submesh : mesh.submeshes) {
            if (slots.at(submesh.material) == materials[slot]) {
                const auto begin = mesh.indices.begin() + static_cast<std::ptrdiff_t>(submesh.firstIndex);
                indices.insert(indices.end(), begin, begin + static_cast<std::ptrdiff_t>(submesh.indexCount));
            }
        }

        submeshes.push_back({.firstIndex = first, .indexCount = static_cast<std::uint32_t>(indices.size()) - first, .material = static_cast<std::uint32_t>(slot)});
    }

    mesh.indices = std::move(indices);
    mesh.submeshes = std::move(submeshes);
}

} // namespace haylen::graphics3d
