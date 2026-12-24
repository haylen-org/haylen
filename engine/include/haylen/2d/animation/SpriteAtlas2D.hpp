#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation2d {

// A sprite atlas JSON in the hash or array layout: frames packed into one texture, with frame tags and slices. Frame tags become animations, slices with a nine-slice center become slices that scale as nine-slices, and the other slices become the boxes, points and pivots of the frames their keys cover, while the user data of a frame names its events.
class SpriteAtlas2D final : public assets::SharedAsset<SpriteAtlas2D> {
  public:
    static void describe(core::TypeBuilder<SpriteAtlas2D>& type);

    // A slice that scales as a nine-slice: its rectangle in the texture and the borders that keep their size around its center.
    struct Slice {
        math::Rect2D source{};
        math::Insets borders{};
    };

    // Reads the hash and array JSON layouts. The document keeps its keys in file order, because frame tags count frames by their position in the file. Rotated frames and tags that repeat a fixed number of times above one are rejected.
    [[nodiscard]] static SpriteAtlas2D parse(const nlohmann::ordered_json& document, graphics::Texture image);

    // Builds an atlas from frames and animations in the order given, such as those an atlas builder packs. Throws `std::invalid_argument` without a texture or for a name given twice.
    [[nodiscard]] static SpriteAtlas2D assemble(graphics::Texture image, std::vector<std::pair<std::string, SpriteFrame2D>> frameList, std::vector<std::pair<std::string, SpriteAnimation2D>> animationList);

    // Returns the frames and animations whose names start with the prefix, named without it, over the same texture, such as one character of an atlas that packs many.
    [[nodiscard]] SpriteAtlas2D subset(std::string_view prefix) const;

    // Returns the image path stored in the document, relative to the document itself.
    [[nodiscard]] static std::string imagePath(const nlohmann::ordered_json& document);

    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }

    [[nodiscard]] bool hasFrame(std::string_view name) const;
    [[nodiscard]] const SpriteFrame2D& getFrame(std::string_view name) const;
    [[nodiscard]] const std::vector<std::string>& getFrameNames() const noexcept {
        return frameOrder;
    }

    [[nodiscard]] bool hasAnimation(std::string_view name) const;
    [[nodiscard]] const SpriteAnimation2D& getAnimation(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getAnimationNames() const;

    [[nodiscard]] bool hasSlice(std::string_view name) const;
    [[nodiscard]] const Slice& getSlice(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getSliceNames() const;

    // Builds an animation that shows the named frames in order.
    [[nodiscard]] SpriteAnimation2D animationFromFrames(const std::vector<std::string>& names, float framesPerSecond, animation::Loop loop = animation::Loop::Loop) const;

  private:
    using Document = nlohmann::ordered_json;

    // The order in which a frame tag plays its frames.
    enum class Direction : std::uint8_t {
        Forward,
        Reverse,
        PingPong,
        PingPongReverse,
    };

    // The names that the JSON files of sprite sheet editors give the directions of frame tags.
    class Directions final : public core::EnumTable<Direction, Directions> {
      public:
        static constexpr std::array<Entry, 4> kNames{{{"forward", Value::Forward}, {"reverse", Value::Reverse}, {"pingpong", Value::PingPong}, {"pingpong_reverse", Value::PingPongReverse}}};
    };

    [[nodiscard]] static math::Rect2D readRect(const Document& value);
    [[nodiscard]] static SpriteFrame2D readFrame(const Document& entry);
    // Throws for a frame that has no area or reaches past the image of the atlas, which would draw pixels the image does not hold.
    static void checkFrame(const std::string& name, const math::Rect2D& source, const graphics::Texture& texture);
    [[nodiscard]] static Direction readTagDirection(const Document& tag);
    [[nodiscard]] static animation::Loop readTagLoop(const Document& tag, Direction direction);
    void readFrameSlice(const Document& slice);

    graphics::Texture texture;
    std::map<std::string, SpriteFrame2D, std::less<>> frames;
    std::vector<std::string> frameOrder;
    std::map<std::string, SpriteAnimation2D, std::less<>> animations;
    std::map<std::string, Slice, std::less<>> slices;
};

} // namespace haylen::animation2d
