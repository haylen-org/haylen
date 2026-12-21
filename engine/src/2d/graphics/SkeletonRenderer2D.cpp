#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"

#include <array>
#include <cstdint>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics2d {

// Slots draw in draw order, and neighbouring slots of one blend mode go into one mesh draw.
void SkeletonRenderer2D::draw(Renderer2D& renderer, const animation2d::Skeleton& skeleton, const DrawOrder& order) {
    const animation2d::SkeletonData& data = skeleton.getData();
    const graphics::Texture& texture = data.getAtlas().getTexture();
    vertices.clear();
    indices.clear();

    // The attachments meet edge to edge and end in the margins of their images, so they keep hard edges.
    DrawOrder run = order;
    for (const std::size_t slot : skeleton.getDrawOrder()) {
        if (!hasGeometry(skeleton.getSlotPose(slot).attachment)) {
            continue;
        }

        const graphics::BlendMode::Type blend = data.getSlots()[slot].blend == graphics::BlendMode::Type::Alpha ? order.blend : data.getSlots()[slot].blend;
        if (!indices.empty() && blend != run.blend) {
            renderer.drawMesh(texture, vertices, indices, run, false);
            vertices.clear();
            indices.clear();
        }

        run.blend = blend;
        appendSlot(skeleton, slot);
    }

    if (!indices.empty()) {
        renderer.drawMesh(texture, vertices, indices, run, false);
    }
}

math::Rect2D SkeletonRenderer2D::getBounds(const animation2d::Skeleton& skeleton) {
    vertices.clear();
    indices.clear();

    for (const std::size_t slot : skeleton.getDrawOrder()) {
        if (hasGeometry(skeleton.getSlotPose(slot).attachment)) {
            appendSlot(skeleton, slot);
        }
    }

    if (vertices.empty()) {
        return math::Rect2D::fromCenter(skeleton.position, {});
    }

    math::Rect2D bounds = math::Rect2D::fromCenter(vertices.front().position, {});
    for (const MeshVertex& vertex : vertices) {
        bounds = bounds.merged(math::Rect2D::fromCenter(vertex.position, {}));
    }

    return bounds;
}

// Regions are the quads of their frames in the space of their bone, trimmed frames cut down to the pixels the atlas keeps, and meshes place each vertex by its bone, or by the weights of its bones, plus the offsets of a deform.
void SkeletonRenderer2D::appendSlot(const animation2d::Skeleton& skeleton, std::size_t slot) {
    const animation2d::SkeletonData& data = skeleton.getData();
    const animation2d::Skeleton::SlotPose& pose = skeleton.getSlotPose(slot);
    const animation2d::SkeletonData::Attachment& attachment = *pose.attachment;
    const animation2d::SpriteFrame& frame = data.getAtlas().getFrame(attachment.frame);
    const math::Vec2 textureSize = data.getAtlas().getTexture().getSize();
    const math::Color tint = skeleton.color * pose.color * attachment.color;
    const math::Transform2D& bone = skeleton.getBoneWorld(data.getSlots()[slot].bone);
    const auto first = static_cast<std::uint32_t>(vertices.size());
    const auto uvOf = [&frame, textureSize](math::Vec2 share) { return (frame.source.getMin() + share * frame.source.getSize()) / textureSize; };

    if (attachment.kind == animation2d::SkeletonData::Attachment::Kind::Region) {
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
                const animation2d::SkeletonData::Attachment::Influence& entry = attachment.influences[influence];
                const math::Vec2 offset = pose.deform.size() > influence * 2 + 1 ? math::Vec2{pose.deform[influence * 2], pose.deform[influence * 2 + 1]} : math::Vec2{};
                placed += skeleton.getBoneWorld(entry.bone).apply(entry.position + offset) * entry.weight;
            }
        } else {
            const math::Vec2 offset = pose.deform.size() > vertex * 2 + 1 ? math::Vec2{pose.deform[vertex * 2], pose.deform[vertex * 2 + 1]} : math::Vec2{};
            placed = bone.apply(attachment.vertices[vertex] + offset);
        }

        vertices.push_back({.position = placed, .uv = uvOf(attachment.uvs[vertex]), .color = tint});
    }

    for (const std::uint32_t index : attachment.triangles) {
        indices.push_back(first + index);
    }
}

bool SkeletonRenderer2D::hasGeometry(const animation2d::SkeletonData::Attachment* attachment) noexcept {
    return attachment != nullptr && (attachment->kind == animation2d::SkeletonData::Attachment::Kind::Region || attachment->kind == animation2d::SkeletonData::Attachment::Kind::Mesh);
}

} // namespace haylen::graphics2d
