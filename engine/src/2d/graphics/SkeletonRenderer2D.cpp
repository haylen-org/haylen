#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"

#include <array>
#include <cstdint>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics2d {

// Slots draw in draw order, and neighboring slots of one blend mode go into one mesh draw.
void SkeletonRenderer2D::draw(Renderer2D& renderer, const animation2d::Pose2D& pose, const DrawOrder2D& order) {
    const animation2d::Skeleton2D& skeleton = pose.getSkeleton();
    const graphics::Texture& texture = skeleton.getAtlas().getTexture();
    vertices.clear();
    indices.clear();

    // The attachments meet edge to edge and end in the margins of their images, so they keep hard edges.
    DrawOrder2D run = order;
    for (const std::size_t slot : pose.getDrawOrder()) {
        if (!hasGeometry(pose.getSlotPose(slot).attachment)) {
            continue;
        }

        const graphics::BlendMode::Type blend = skeleton.getSlots()[slot].blend == graphics::BlendMode::Type::Alpha ? order.blend : skeleton.getSlots()[slot].blend;
        if (!indices.empty() && blend != run.blend) {
            renderer.drawMesh(texture, vertices, indices, {.order = run, .fadeEdges = false});
            vertices.clear();
            indices.clear();
        }

        run.blend = blend;
        appendSlot(pose, slot);
    }

    if (!indices.empty()) {
        renderer.drawMesh(texture, vertices, indices, {.order = run, .fadeEdges = false});
    }
}

math::Rect2D SkeletonRenderer2D::getBounds(const animation2d::Pose2D& pose) {
    vertices.clear();
    indices.clear();

    for (const std::size_t slot : pose.getDrawOrder()) {
        if (hasGeometry(pose.getSlotPose(slot).attachment)) {
            appendSlot(pose, slot);
        }
    }

    if (vertices.empty()) {
        return math::Rect2D::fromCenter(pose.position, {});
    }

    math::Rect2D bounds = math::Rect2D::fromCenter(vertices.front().position, {});
    for (const MeshVertex2D& vertex : vertices) {
        bounds = bounds.merged(math::Rect2D::fromCenter(vertex.position, {}));
    }

    return bounds;
}

// Regions are the quads of their frames in the space of their bone, trimmed frames cut down to the pixels the atlas keeps, and meshes place each vertex by its bone, or by the weights of its bones, plus the offsets of a deform.
void SkeletonRenderer2D::appendSlot(const animation2d::Pose2D& pose, std::size_t slot) {
    const animation2d::Skeleton2D& skeleton = pose.getSkeleton();
    const animation2d::Pose2D::SlotPose& slotPose = pose.getSlotPose(slot);
    const animation2d::Skeleton2D::Attachment& attachment = *slotPose.attachment;
    const animation2d::SpriteFrame2D& frame = skeleton.getAtlas().getFrame(attachment.frame);
    const math::Vec2 textureSize = skeleton.getAtlas().getTexture().getSize();
    const math::Color tint = pose.color * slotPose.color * attachment.color;
    const math::Transform2D& bone = pose.getBoneWorld(skeleton.getSlots()[slot].bone);
    const auto first = static_cast<std::uint32_t>(vertices.size());
    const auto uvOf = [&frame, textureSize](math::Vec2 share) { return (frame.source.getMin() + share * frame.source.getSize()) / textureSize; };

    if (attachment.kind == animation2d::Skeleton2D::Attachment::Kind::Region) {
        const math::Vec2 size = attachment.size.isZero() ? frame.originalSize : attachment.size;
        const math::Vec2 stretch = size / frame.originalSize;
        const math::Vec2 corner = -size * 0.5F + frame.offset * stretch;
        const math::Vec2 extent = frame.source.getSize() * stretch;
        const math::Transform2D place = bone * math::Transform2D::compose(attachment.position, attachment.rotation, attachment.scale);
        const std::array<math::Vec2, 4> shares{math::Vec2{0.0F, 0.0F}, math::Vec2{1.0F, 0.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{0.0F, 1.0F}};
        for (const math::Vec2 share : shares) {
            vertices.push_back({.position = place.apply(corner + extent * share), .uv = uvOf(share), .color = tint});
        }

        for (const std::uint32_t index : {0U, 1U, 2U, 0U, 2U, 3U}) {
            indices.push_back(first + index);
        }

        return;
    }

    const std::size_t count = attachment.getVertexCount();
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        math::Vec2 placed{};
        if (attachment.isWeighted()) {
            for (std::size_t influence = attachment.influenceStarts[vertex]; influence < attachment.influenceStarts[vertex + 1]; ++influence) {
                const animation2d::Skeleton2D::Attachment::Influence& entry = attachment.influences[influence];
                const math::Vec2 offset = slotPose.deform.size() > influence * 2 + 1 ? math::Vec2{slotPose.deform[influence * 2], slotPose.deform[influence * 2 + 1]} : math::Vec2{};
                placed += pose.getBoneWorld(entry.bone).apply(entry.position + offset) * entry.weight;
            }
        } else {
            const math::Vec2 offset = slotPose.deform.size() > vertex * 2 + 1 ? math::Vec2{slotPose.deform[vertex * 2], slotPose.deform[vertex * 2 + 1]} : math::Vec2{};
            placed = bone.apply(attachment.vertices[vertex] + offset);
        }

        vertices.push_back({.position = placed, .uv = uvOf(attachment.uvs[vertex]), .color = tint});
    }

    for (const std::uint32_t index : attachment.triangles) {
        indices.push_back(first + index);
    }
}

bool SkeletonRenderer2D::hasGeometry(const animation2d::Skeleton2D::Attachment* attachment) noexcept {
    return attachment != nullptr && (attachment->kind == animation2d::Skeleton2D::Attachment::Kind::Region || attachment->kind == animation2d::Skeleton2D::Attachment::Kind::Mesh);
}

} // namespace haylen::graphics2d
