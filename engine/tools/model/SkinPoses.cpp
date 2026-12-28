#include "model/SkinPoses.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>

#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::tools::model {

SkinPoses::SkinPoses(const gltf::GltfDocument3D& document, std::size_t mesh) {
    const auto owner = std::ranges::find_if(document.nodes, [mesh](const gltf::GltfNode3D& node) { return node.mesh == mesh && node.skin; });
    if (owner == document.nodes.end()) {
        return;
    }

    const gltf::GltfSkin3D& skin = document.skins[*owner->skin];
    const std::vector<math::Vec3> pivots = readPivots(document, skin);
    std::map<std::size_t, std::size_t> places;
    for (std::size_t joint = 0; joint < skin.joints.size(); ++joint) {
        places.emplace(skin.joints[joint], joint);
    }

    // The joints above each one, from the root of the skin on, end with the joint itself.
    const std::array<math::Vec3, 2> axes{math::Vec3::right(), math::Vec3::forward()};
    for (std::size_t joint = 0; joint < skin.joints.size(); ++joint) {
        std::vector<std::size_t> chain;
        for (std::optional<std::size_t> node = skin.joints[joint]; node; node = document.nodes[*node].parent) {
            if (const auto place = places.find(*node); place != places.end()) {
                chain.push_back(place->second);
            }
        }

        std::ranges::reverse(chain);
        for (std::size_t pose = 0; pose < poses.size(); ++pose) {
            math::Mat4 bent = math::Mat4::identity();
            for (std::size_t step = 1; step < chain.size(); ++step) {
                const math::Vec3 pivot = pivots[chain[step]];
                const math::Quat turn = math::Quat::fromAxisAngle(axes[pose], step % 2 == 1 ? kTurn : -kTurn);
                bent = bent * math::Mat4::compose(pivot, turn, {1.0F, 1.0F, 1.0F}) * math::Mat4::compose(pivot * -1.0F, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
            }

            poses[pose].push_back(bent);
        }
    }
}

std::vector<math::Vec3> SkinPoses::readPivots(const gltf::GltfDocument3D& document, const gltf::GltfSkin3D& skin) {
    std::vector<math::Vec3> pivots(skin.joints.size());
    if (!skin.inverseBindMatrices) {
        return pivots;
    }

    const std::vector<float> inverses = gltf::AccessorReader3D::readFloats(document, *skin.inverseBindMatrices);
    for (std::size_t joint = 0; joint < pivots.size() && joint * 16 + 16 <= inverses.size(); ++joint) {
        std::array<math::Vec4, 4> columns{};
        for (std::size_t column = 0; column < columns.size(); ++column) {
            const std::size_t first = joint * 16 + column * 4;
            columns[column] = {inverses[first], inverses[first + 1], inverses[first + 2], inverses[first + 3]};
        }

        const math::Mat4 inverse = math::Mat4::fromColumns(columns[0], columns[1], columns[2], columns[3]);
        if (inverse.isInvertible()) {
            pivots[joint] = inverse.getInverse().getTranslation();
        }
    }

    return pivots;
}

std::vector<SkinPoses::Pose> SkinPoses::bend(const graphics3d::MeshData3D& mesh) const {
    std::vector<Pose> bent;
    if (poses.front().empty() || mesh.joints.empty()) {
        return bent;
    }

    for (const std::vector<math::Mat4>& joints : poses) {
        Pose& pose = bent.emplace_back();
        for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex) {
            const std::array<float, 4> weights{mesh.weights[vertex].x, mesh.weights[vertex].y, mesh.weights[vertex].z, mesh.weights[vertex].w};
            math::Vec3 position;
            math::Vec3 normal;
            float whole = 0.0F;
            for (std::size_t influence = 0; influence < weights.size(); ++influence) {
                const std::size_t joint = mesh.joints[vertex][influence];
                if (weights[influence] <= 0.0F || joint >= joints.size()) {
                    continue;
                }

                position += joints[joint].apply(mesh.positions[vertex]) * weights[influence];
                normal += mesh.normals.empty() ? math::Vec3{} : joints[joint].applyVector(mesh.normals[vertex]) * weights[influence];
                whole += weights[influence];
            }

            pose.positions.push_back(whole > 0.0F ? position / whole : mesh.positions[vertex]);
            if (!mesh.normals.empty()) {
                pose.normals.push_back(whole > 0.0F ? normal.getNormalized() : mesh.normals[vertex]);
            }
        }
    }

    return bent;
}

} // namespace haylen::tools::model
