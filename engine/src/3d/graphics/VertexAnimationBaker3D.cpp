#include "haylen/3d/graphics/VertexAnimationBaker3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/ModelShape3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"

namespace haylen::graphics3d {

VertexAnimationData3D VertexAnimationBaker3D::bake(const ModelData3D& model, const Options& options) {
    ModelShape3D shape(model, options.node);
    return VertexAnimationBaker3D(model, options, shape).run();
}

VertexAnimationBaker3D::VertexAnimationBaker3D(const ModelData3D& source, const Options& settings, ModelShape3D& parts) : model(source), options(settings), shape(parts) {
    if (!std::isfinite(options.framesPerSecond) || options.framesPerSecond <= 0.0F) {
        throw std::invalid_argument("A vertex animation bakes at a finite number of frames per second above 0.");
    }
}

VertexAnimationData3D VertexAnimationBaker3D::run() {
    // The frames are counted before the first one bakes, so clips that do not fit fail at once.
    const std::vector<std::shared_ptr<const animation3d::Clip3D>> clips = pickClips();
    const std::size_t vertices = shape.getVertexCount();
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
    std::optional<animation3d::Pose3D>& pose = shape.getPose();
    if (pose) {
        sampler.emplace(clip, model.skeleton);
        boneCursors.resize(sampler->getBoundTrackCount());
    }

    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float time = steps > 0 ? duration * static_cast<float>(frame) / static_cast<float>(steps) : 0.0F;
        shape.rest();
        clip->sample(time, values, cursors);
        move(tracks, values);
        if (pose) {
            sampler->sample(time, pose->getLocalTransforms(), boneCursors);
            pose->computeModelMatrices();
        }

        MeshData3D mesh = shape.join(options.tangents);
        sequence.frames.push_back(VertexAnimationData3D::Frame::fromMesh(mesh));
        if (!joined) {
            materials = shape.joinSlots(mesh);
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

void VertexAnimationBaker3D::move(std::span<const NodeTrack> tracks, std::span<const float> values) {
    for (const NodeTrack& track : tracks) {
        const std::span<const float> value = values.subspan(track.offset, track.count);
        ModelShape3D::NodeState& state = shape.getState(track.node);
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

    shape.placeAll();
}

} // namespace haylen::graphics3d
