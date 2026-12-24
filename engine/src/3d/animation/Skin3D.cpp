#include "haylen/3d/animation/Skin3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/animation/GltfAccessors3D.hpp"
#include "haylen/3d/animation/GltfNodeNames3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/math/MatrixBatch.hpp"

namespace haylen::animation3d {

Skin3D::Skin3D(std::shared_ptr<const Skeleton3D> bent, std::vector<Joint> skinJoints) : skeleton(std::move(bent)), joints(std::move(skinJoints)) {
    if (!skeleton) {
        throw std::invalid_argument("A skin needs the skeleton whose bones bend it.");
    }

    if (joints.empty() || joints.size() > Skeleton3D::kMaxBones) {
        throw std::invalid_argument(std::format("A skin holds from 1 to {} joints, while it was given {}.", Skeleton3D::kMaxBones, joints.size()));
    }

    inverseBindMatrices.reserve(joints.size());
    bindTurns.reserve(joints.size());
    for (std::size_t index = 0; index < joints.size(); ++index) {
        const Joint& joint = joints[index];
        if (joint.bone >= skeleton->getBoneCount()) {
            throw std::invalid_argument(std::format("Joint {} of a skin names bone {} of a skeleton of {} bones.", index, joint.bone, skeleton->getBoneCount()));
        }

        const bool finite = std::ranges::all_of(joint.inverseBindMatrix.values, [](float value) { return std::isfinite(value); });
        if (!finite || !joint.inverseBindMatrix.isAffine()) {
            throw std::invalid_argument(std::format("The inverse bind matrix of joint {} of a skin is not a finite affine matrix, whose last row is 0, 0, 0 and 1.", index));
        }

        // A matrix that scales an axis to zero, or so far that the length of the axis is no finite number, holds no rotation that a dual quaternion could take.
        const math::Mat3 linear = joint.inverseBindMatrix.getLinear();
        const math::Vec3 lengths{linear.getColumn(0).getLength(), linear.getColumn(1).getLength(), linear.getColumn(2).getLength()};
        const bool flat = lengths.x == 0.0F || lengths.y == 0.0F || lengths.z == 0.0F || !lengths.isFinite();
        inverseBindMatrices.push_back(joint.inverseBindMatrix);
        bindTurns.push_back(flat ? std::nullopt : std::optional(getTurn(math::Transform3D::fromMatrix(joint.inverseBindMatrix))));
    }
}

Skin3D Skin3D::fromGltf(const gltf::GltfDocument3D& document, std::size_t skin, std::shared_ptr<const Skeleton3D> skeleton) {
    if (skin >= document.skins.size()) {
        throw std::out_of_range(std::format("The glTF file \"{}\" has {} skins, so it has no skin {}.", document.file, document.skins.size(), skin));
    }

    if (!skeleton) {
        throw std::invalid_argument("A skin needs the skeleton whose bones bend it.");
    }

    const gltf::GltfSkin3D& source = document.skins[skin];
    const std::string owner = std::format("skin {} of the glTF file \"{}\"", skin, document.file);
    if (source.joints.empty() || source.joints.size() > Skeleton3D::kMaxBones) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::LimitExceeded, std::format("The {} has {} joints, while a skin holds from 1 to {}. Export the model again from the tool that made it with fewer bones.", owner, source.joints.size(), Skeleton3D::kMaxBones));
    }

    std::vector<float> matrices;
    if (source.inverseBindMatrices) {
        if (*source.inverseBindMatrices < document.accessors.size() && document.accessors[*source.inverseBindMatrices].type != gltf::GltfAccessor3D::Type::Mat4) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::AccessorFormat, std::format("The inverse bind matrices of the {} are not an accessor of matrices. Export the model again from the tool that made it, so it follows glTF 2.0.", owner));
        }

        matrices = GltfAccessors3D::readFloats(document, *source.inverseBindMatrices, owner);
        if (matrices.size() < source.joints.size() * 16) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidInverseBindMatrix, std::format("The {} holds fewer inverse bind matrices than its {} joints. Export the model again from the tool that made it, so it follows glTF 2.0.", owner, source.joints.size()));
        }
    }

    const std::vector<std::string> names = GltfNodeNames3D::of(document);
    std::vector<Joint> skinJoints;
    skinJoints.reserve(source.joints.size());
    for (std::size_t index = 0; index < source.joints.size(); ++index) {
        const std::size_t node = source.joints[index];
        const std::optional<std::size_t> bone = node < names.size() ? skeleton->findBone(names[node]) : std::nullopt;
        if (!bone) {
            throw std::invalid_argument(std::format("Joint {} of skin {} of the glTF file \"{}\" is node {}, which the skeleton has no bone of. Make the skeleton of the same skin.", index, skin, document.file, node));
        }

        Joint joint{.bone = *bone};
        if (!matrices.empty()) {
            std::copy_n(matrices.begin() + static_cast<std::ptrdiff_t>(index * 16), 16, joint.inverseBindMatrix.values.begin());
        }

        skinJoints.push_back(joint);
    }

    // The joints are within the limit and name bones of the skeleton, so what the skin refuses is an inverse bind matrix of the file.
    try {
        return Skin3D(std::move(skeleton), std::move(skinJoints));
    } catch (const std::invalid_argument& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidInverseBindMatrix, std::format("The {} does not make a skin. {} Export the model again from the tool that made it, so it follows glTF 2.0.", owner, error.what()));
    }
}

void Skin3D::checkPose(const Pose3D& pose, std::size_t paletteSize) const {
    if (pose.getSkeletonPointer() != skeleton) {
        throw std::invalid_argument("The pose belongs to another skeleton than the skin.");
    }

    if (paletteSize != joints.size()) {
        throw std::invalid_argument(std::format("The palette of a skin of {} joints holds {} entries, while {} were given.", joints.size(), joints.size(), paletteSize));
    }
}

void Skin3D::computePalette(const Pose3D& pose, std::span<math::Mat4> palette) const {
    checkPose(pose, palette.size());
    const std::span<const math::Mat4> model = pose.getModelMatrices();
    for (std::size_t index = 0; index < joints.size(); ++index) {
        palette[index] = model[joints[index].bone];
    }

    math::MatrixBatch::multiplyPairs(palette, inverseBindMatrices, palette);
}

math::Transform3D Skin3D::getTurn(const math::Transform3D& placed) noexcept {
    return {.rotation = placed.rotation, .scale = {std::copysign(1.0F, placed.scale.x), std::copysign(1.0F, placed.scale.y), std::copysign(1.0F, placed.scale.z)}};
}

// The rotation of a bone in the space of the skeleton is the rotation of each bone above it in turn, which holds even where a scale of zero hides a bone from its matrix. The mirrors of the bones go along, since those of a bone that is mirrored at rest meet the ones of its inverse bind matrix.
void Skin3D::computeDualQuatPalette(const Pose3D& pose, std::span<math::DualQuat> palette) const {
    checkPose(pose, palette.size());
    const std::span<const math::Mat4> model = pose.getModelMatrices();
    const std::span<const math::Transform3D> local = pose.getLocalTransforms();
    const std::span<const Skeleton3D::Bone> bones = skeleton->getBones();
    for (std::size_t index = 0; index < joints.size(); ++index) {
        const std::size_t bone = joints[index].bone;
        math::Transform3D turn = getTurn(local[bone]);
        for (std::optional<std::size_t> parent = bones[bone].parent; parent; parent = bones[*parent].parent) {
            turn = getTurn(local[*parent]) * turn;
        }

        if (!bindTurns[index]) {
            throw std::domain_error(std::format("The inverse bind matrix of joint {} of the skin scales an axis to zero or to infinity, so it holds no rotation for dual quaternion skinning. Skin it with matrices.", index));
        }

        const math::Vec3 translation = model[bone].apply(inverseBindMatrices[index].getTranslation());
        palette[index] = math::DualQuat::fromRotationTranslation((turn * *bindTurns[index]).foldMirrors().rotation.getNormalized(), translation);
    }
}

void Skin3D::writeRows(std::span<const math::Mat4> palette, std::span<float> rows) {
    if (rows.size() != palette.size() * kRowFloats) {
        throw std::invalid_argument(std::format("The rows of a palette of {} joints take {} floats, while {} were given.", palette.size(), palette.size() * kRowFloats, rows.size()));
    }

    for (std::size_t index = 0; index < palette.size(); ++index) {
        float* row = rows.data() + index * kRowFloats;
        for (std::size_t line = 0; line < 3; ++line) {
            for (std::size_t column = 0; column < 4; ++column) {
                row[line * 4 + column] = palette[index].get(line, column);
            }
        }
    }
}

} // namespace haylen::animation3d
