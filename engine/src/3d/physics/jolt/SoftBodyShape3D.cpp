#include "3d/physics/jolt/SoftBodyShape3D.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

#include "3d/physics/jolt/Converter3D.hpp"

namespace haylen::physics3d::jolt {

SoftBodyShape3D::SoftBodyShape3D(const Settings& settings) : physics3d::SoftBodyShape3D(settings.vertices, settings.faces, settings.pinned, settings.inverseBinds.size()), inverseMass(computeInverseMass(settings)), shared(build(settings, inverseMass)) {}

const SoftBodyShape3D& SoftBodyShape3D::of(const physics3d::SoftBodyShape3D& value) {
    return dynamic_cast<const SoftBodyShape3D&>(value);
}

// The mass spreads over the vertices that are not pinned, and over every vertex when the template pins them all, so a vertex that stops being pinned takes a share of it.
float SoftBodyShape3D::computeInverseMass(const Settings& settings) {
    std::vector<bool> pinned(settings.vertices.size(), false);
    for (const std::uint32_t vertex : settings.pinned) {
        pinned[vertex] = true;
    }

    const auto free = static_cast<std::size_t>(std::ranges::count(pinned, false));
    const std::size_t sharing = free > 0 ? free : settings.vertices.size();
    return static_cast<float>(sharing) / settings.mass;
}

JPH::Ref<JPH::SoftBodySharedSettings> SoftBodyShape3D::build(const Settings& settings, float inverseMass) {
    JPH::Ref<JPH::SoftBodySharedSettings> shared = new JPH::SoftBodySharedSettings;
    std::vector<bool> pinned(settings.vertices.size(), false);
    for (const std::uint32_t vertex : settings.pinned) {
        pinned[vertex] = true;
    }

    shared->mVertices.reserve(settings.vertices.size());
    for (std::size_t index = 0; index < settings.vertices.size(); ++index) {
        const math::Vec3 position = settings.vertices[index];
        shared->mVertices.emplace_back(JPH::Float3(position.x, position.y, position.z), JPH::Float3(0.0F, 0.0F, 0.0F), pinned[index] ? 0.0F : inverseMass);
    }

    for (const std::array<std::uint32_t, 3>& face : settings.faces) {
        shared->AddFace(JPH::SoftBodySharedSettings::Face(face[0], face[1], face[2]));
    }

    JPH::SoftBodySharedSettings::EBendType bend = JPH::SoftBodySharedSettings::EBendType::None;
    if (settings.bend == Bend::Distance) {
        bend = JPH::SoftBodySharedSettings::EBendType::Distance;
    } else if (settings.bend == Bend::Dihedral) {
        bend = JPH::SoftBodySharedSettings::EBendType::Dihedral;
    }

    const JPH::SoftBodySharedSettings::VertexAttributes attributes(settings.stretchCompliance, settings.shearCompliance, settings.bendCompliance);
    shared->CreateConstraints(&attributes, 1, bend, kQuadTolerance);
    addEdges(*shared, settings);
    for (const std::array<std::uint32_t, 4>& tetrahedron : settings.tetrahedra) {
        shared->mVolumeConstraints.emplace_back(tetrahedron[0], tetrahedron[1], tetrahedron[2], tetrahedron[3], settings.volumeCompliance);
    }

    shared->CalculateVolumeConstraintVolumes();
    if (settings.tether != Tether::None) {
        addTethers(*shared, settings);
    }

    addSkin(*shared, settings);
    shared->Optimize();
    return shared;
}

// An edge between two pinned vertices holds nothing, so it is left out, as the faces leave theirs out.
void SoftBodyShape3D::addEdges(JPH::SoftBodySharedSettings& shared, const Settings& settings) {
    std::vector<std::pair<std::uint32_t, std::uint32_t>> existing;
    existing.reserve(shared.mEdgeConstraints.size());
    for (const JPH::SoftBodySharedSettings::Edge& edge : shared.mEdgeConstraints) {
        existing.emplace_back(std::min(edge.mVertex[0], edge.mVertex[1]), std::max(edge.mVertex[0], edge.mVertex[1]));
    }

    std::ranges::sort(existing);
    for (const Edge& edge : settings.edges) {
        const std::pair<std::uint32_t, std::uint32_t> key{std::min(edge.first, edge.second), std::max(edge.first, edge.second)};
        const bool holds = shared.mVertices[edge.first].mInvMass > 0.0F || shared.mVertices[edge.second].mInvMass > 0.0F;
        if (!holds || std::ranges::binary_search(existing, key)) {
            continue;
        }

        shared.mEdgeConstraints.emplace_back(edge.first, edge.second, edge.bend ? settings.bendCompliance : settings.stretchCompliance);
    }

    shared.CalculateEdgeLengths();
}

// Each vertex finds the pinned vertices closest along the edges, every one of them when paths of the same length lead to several, such as the middle of a cloth pinned at its corners, so a symmetric cloth hangs from all its pins alike. Each tether reaches that far, or as far as the straight line to its pin for a straight tether.
void SoftBodyShape3D::addTethers(JPH::SoftBodySharedSettings& shared, const Settings& settings) {
    const std::size_t count = shared.mVertices.size();
    std::vector<std::vector<std::pair<std::uint32_t, float>>> neighbors(count);
    for (const JPH::SoftBodySharedSettings::Edge& edge : shared.mEdgeConstraints) {
        neighbors[edge.mVertex[0]].emplace_back(edge.mVertex[1], edge.mRestLength);
        neighbors[edge.mVertex[1]].emplace_back(edge.mVertex[0], edge.mRestLength);
    }

    std::vector<float> distances(count, std::numeric_limits<float>::infinity());
    std::vector<std::vector<std::uint32_t>> sources(count);
    using Open = std::pair<float, std::uint32_t>;
    std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
    for (const std::uint32_t vertex : settings.pinned) {
        distances[vertex] = 0.0F;
        sources[vertex] = {vertex};
        open.emplace(0.0F, vertex);
    }

    while (!open.empty()) {
        const auto [distance, vertex] = open.top();
        open.pop();
        if (distance > distances[vertex]) {
            continue;
        }

        for (const auto& [neighbor, length] : neighbors[vertex]) {
            const float reach = distance + length;
            const float tie = kTetherTie * reach;
            if (reach < distances[neighbor] - tie) {
                distances[neighbor] = reach;
                sources[neighbor] = sources[vertex];
                open.emplace(reach, neighbor);
            } else if (reach <= distances[neighbor] + tie && joinSources(sources[neighbor], sources[vertex])) {
                open.emplace(distances[neighbor], neighbor);
            }
        }
    }

    for (std::uint32_t vertex = 0; vertex < count; ++vertex) {
        if (shared.mVertices[vertex].mInvMass == 0.0F) {
            continue;
        }

        for (const std::uint32_t source : sources[vertex]) {
            const JPH::Vec3 straight = JPH::Vec3(shared.mVertices[vertex].mPosition) - JPH::Vec3(shared.mVertices[source].mPosition);
            const float reach = settings.tether == Tether::Geodesic ? distances[vertex] : straight.Length();
            shared.mLRAConstraints.emplace_back(source, vertex, reach * settings.tetherStretch);
        }
    }
}

// Adds the pins of `from` that `into` lacks, and returns whether it gained any.
bool SoftBodyShape3D::joinSources(std::vector<std::uint32_t>& into, const std::vector<std::uint32_t>& from) {
    bool gained = false;
    for (const std::uint32_t source : from) {
        if (std::ranges::find(into, source) == into.end()) {
            into.push_back(source);
            gained = true;
        }
    }

    return gained;
}

// Jolt reads the weights of a skinned vertex up to the first one of zero, so the weights above zero come first.
void SoftBodyShape3D::addSkin(JPH::SoftBodySharedSettings& shared, const Settings& settings) {
    for (std::size_t joint = 0; joint < settings.inverseBinds.size(); ++joint) {
        shared.mInvBindMatrices.emplace_back(static_cast<JPH::uint32>(joint), Converter3D::toJolt(settings.inverseBinds[joint]));
    }

    for (const SkinnedVertex& vertex : settings.skinned) {
        const float backStop = vertex.backStopDistance.value_or(FLT_MAX);
        JPH::SoftBodySharedSettings::Skinned skinned(vertex.vertex, vertex.maxDistance, backStop, vertex.backStopRadius);
        std::size_t used = 0;
        for (const SkinWeight& weight : vertex.weights) {
            if (weight.weight > 0.0F) {
                skinned.mWeights[used] = JPH::SoftBodySharedSettings::SkinWeight(weight.joint, weight.weight);
                ++used;
            }
        }

        skinned.NormalizeWeights();
        shared.mSkinnedConstraints.push_back(skinned);
    }

    if (!settings.skinned.empty()) {
        shared.CalculateSkinnedConstraintNormals();
    }
}

} // namespace haylen::physics3d::jolt
