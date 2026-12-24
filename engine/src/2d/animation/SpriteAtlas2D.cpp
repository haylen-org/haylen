#include "haylen/2d/animation/SpriteAtlas2D.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"

namespace haylen::animation2d {

void SpriteAtlas2D::describe(core::TypeBuilder<SpriteAtlas2D>& type) {
    type.name("SpriteAtlas2D");
}

math::Rect2D SpriteAtlas2D::readRect(const Document& value) {
    return {core::JsonNumber::toFloat(value.at("x")), core::JsonNumber::toFloat(value.at("y")), core::JsonNumber::toFloat(value.at("w")), core::JsonNumber::toFloat(value.at("h"))};
}

void SpriteAtlas2D::checkFrame(const std::string& name, const math::Rect2D& source, const graphics::Texture& texture) {
    const float width = static_cast<float>(texture.getWidth());
    const float height = static_cast<float>(texture.getHeight());
    if (source.width <= 0.0F || source.height <= 0.0F || source.x < 0.0F || source.y < 0.0F || source.getRight() > width || source.getBottom() > height) {
        throw std::invalid_argument("The frame \"" + name + "\" of the atlas must lie inside its image of " + std::to_string(texture.getWidth()) + " by " + std::to_string(texture.getHeight()) + " pixels, with an area.");
    }
}

SpriteFrame2D SpriteAtlas2D::readFrame(const Document& entry) {
    if (entry.value("rotated", false)) {
        throw std::invalid_argument("Rotated atlas frames are not supported. Disable rotation in the packer.");
    }

    SpriteFrame2D frame;
    frame.source = readRect(entry.at("frame"));
    frame.originalSize = frame.source.getSize();
    if (entry.contains("spriteSourceSize") && entry.contains("sourceSize")) {
        frame.offset = readRect(entry.at("spriteSourceSize")).getMin();
        frame.originalSize = {core::JsonNumber::toFloat(entry.at("sourceSize").at("w")), core::JsonNumber::toFloat(entry.at("sourceSize").at("h"))};
    }

    if (entry.contains("duration")) {
        frame.duration = core::JsonNumber::toFloat(entry.at("duration")) / 1000.0F;
    }

    // The user data of a frame names its events, separated by commas.
    const std::string data = entry.value("data", std::string());
    std::size_t begin = 0;
    while (begin < data.size()) {
        const std::size_t end = std::min(data.find(',', begin), data.size());
        const std::size_t first = data.find_first_not_of(' ', begin);
        if (first < end) {
            frame.events.push_back(data.substr(first, data.find_last_not_of(' ', end - 1) - first + 1));
        }

        begin = end + 1;
    }

    return frame;
}

// A key of a slice holds from its frame until the frame of the next key, the last key until the last frame, and a key without an area hides the slice. A slice whose user data is `point` marks a point at the pivot of each key, or at the middle of its bounds, and every other slice marks a box, whose key pivot also becomes the pivot of the frames it covers.
void SpriteAtlas2D::readFrameSlice(const Document& slice) {
    const std::string name = slice.at("name").get<std::string>();
    const bool point = slice.value("data", std::string()) == "point";
    const Document& keys = slice.at("keys");
    for (std::size_t index = 0; index < keys.size(); ++index) {
        const Document& key = keys.at(index);
        const auto first = key.value("frame", std::size_t{0});
        const std::size_t end = index + 1 < keys.size() ? keys.at(index + 1).value("frame", frameOrder.size()) : frameOrder.size();
        if (first >= frameOrder.size() || end > frameOrder.size() || end < first) {
            throw std::out_of_range("The slice \"" + name + "\" has a key for a frame that does not exist.");
        }

        const math::Rect2D bounds = readRect(key.at("bounds"));
        if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
            continue;
        }

        const std::optional<math::Vec2> pivot = key.contains("pivot") ? std::optional(bounds.getMin() + math::Vec2{core::JsonNumber::toFloat(key.at("pivot").at("x")), core::JsonNumber::toFloat(key.at("pivot").at("y"))}) : std::nullopt;
        for (std::size_t place = first; place < end; ++place) {
            SpriteFrame2D& frame = frames.at(frameOrder[place]);
            if (point) {
                frame.points.push_back({.name = name, .position = pivot.value_or(bounds.getCenter())});
                continue;
            }

            frame.boxes.push_back({.name = name, .area = bounds});

            if (pivot) {
                frame.pivot = pivot;
            }
        }
    }
}

SpriteAtlas2D::Direction SpriteAtlas2D::readTagDirection(const Document& tag) {
    const std::string name = tag.value("direction", std::string(Directions::name(Direction::Forward)));
    const std::optional<Direction> direction = Directions::fromName(name);
    if (!direction) {
        throw std::invalid_argument("The direction of a frame tag must be \"forward\", \"reverse\", \"pingpong\" or \"pingpong_reverse\", not \"" + name + "\".");
    }

    return *direction;
}

animation::Loop SpriteAtlas2D::readTagLoop(const Document& tag, Direction direction) {
    // The repeat count is stored as text, and an absent, empty or zero count means forever.
    const std::string text = tag.value("repeat", std::string());
    unsigned int repeats = 0;
    const auto [end, failure] = std::from_chars(text.data(), text.data() + text.size(), repeats);
    if (!text.empty() && (failure != std::errc{} || end != text.data() + text.size())) {
        throw std::invalid_argument("The frame tag \"" + tag.at("name").get<std::string>() + "\" repeats \"" + text + "\" times, which is no count. Leave its repeat count empty to loop forever or set it to 1 to play once.");
    }

    if (repeats > 1) {
        throw std::invalid_argument("The frame tag \"" + tag.at("name").get<std::string>() + "\" repeats more than once, which atlases do not support. Leave its repeat count empty to loop forever or set it to 1 to play once.");
    }

    if (repeats == 1) {
        return animation::Loop::Once;
    }

    return direction == Direction::PingPong || direction == Direction::PingPongReverse ? animation::Loop::PingPong : animation::Loop::Loop;
}

SpriteAtlas2D SpriteAtlas2D::assemble(graphics::Texture image, std::vector<std::pair<std::string, SpriteFrame2D>> frameList, std::vector<std::pair<std::string, SpriteAnimation2D>> animationList) {
    if (!image.isValid()) {
        throw std::invalid_argument("A sprite atlas needs its texture.");
    }

    SpriteAtlas2D atlas;
    atlas.texture = std::move(image);
    for (auto& [name, frame] : frameList) {
        checkFrame(name, frame.source, atlas.texture);

        if (!atlas.frames.emplace(name, std::move(frame)).second) {
            throw std::invalid_argument("The atlas has the frame \"" + name + "\" twice.");
        }

        atlas.frameOrder.push_back(name);
    }

    for (auto& [name, animation] : animationList) {
        animation.texture = atlas.texture;
        if (!atlas.animations.emplace(name, std::move(animation)).second) {
            throw std::invalid_argument("The atlas has the animation \"" + name + "\" twice.");
        }
    }

    return atlas;
}

SpriteAtlas2D SpriteAtlas2D::subset(std::string_view prefix) const {
    SpriteAtlas2D result;
    result.texture = texture;
    for (const std::string& name : frameOrder) {
        if (name.starts_with(prefix)) {
            result.frames.emplace(name.substr(prefix.size()), frames.find(name)->second);
            result.frameOrder.push_back(name.substr(prefix.size()));
        }
    }

    for (const auto& [name, animation] : animations) {
        if (name.starts_with(prefix)) {
            result.animations.emplace(name.substr(prefix.size()), animation);
        }
    }

    for (const auto& [name, slice] : slices) {
        if (name.starts_with(prefix)) {
            result.slices.emplace(name.substr(prefix.size()), slice);
        }
    }

    return result;
}

SpriteAtlas2D SpriteAtlas2D::parse(const Document& document, graphics::Texture image) {
    if (!image.isValid()) {
        throw std::invalid_argument("A sprite atlas needs its texture.");
    }

    SpriteAtlas2D atlas;
    atlas.texture = std::move(image);

    const Document& frameList = document.at("frames");
    if (frameList.is_object()) {
        for (const auto& [name, entry] : frameList.items()) {
            atlas.frames.emplace(name, readFrame(entry));
            atlas.frameOrder.push_back(name);
        }
    } else {
        for (const Document& entry : frameList) {
            const std::string name = entry.at("filename").get<std::string>();
            if (!atlas.frames.emplace(name, readFrame(entry)).second) {
                throw std::invalid_argument("The atlas has the frame \"" + name + "\" twice.");
            }

            atlas.frameOrder.push_back(name);
        }
    }

    for (const std::string& name : atlas.frameOrder) {
        checkFrame(name, atlas.frames.find(name)->second.source, atlas.texture);
    }

    const Document meta = document.value("meta", Document::object());

    // Slices come first, so the frames that tags copy carry their boxes, points and pivots.
    for (const Document& slice : meta.value("slices", Document::array())) {
        const Document& key = slice.at("keys").at(0);
        if (!key.contains("center")) {
            atlas.readFrameSlice(slice);
            continue;
        }

        // The bounds of a slice key are relative to the untrimmed canvas of the frame the key names, whose trimmed pixels sit somewhere in the packed texture.
        const std::string name = slice.at("name").get<std::string>();
        const auto place = key.value("frame", std::size_t{0});
        if (place >= atlas.frameOrder.size()) {
            throw std::out_of_range("The slice \"" + name + "\" has a key for a frame that does not exist.");
        }

        const SpriteFrame2D& frame = atlas.frames.at(atlas.frameOrder[place]);
        const math::Rect2D bounds = readRect(key.at("bounds"));
        const math::Rect2D center = readRect(key.at("center"));

        if (!math::Rect2D{frame.offset.x, frame.offset.y, frame.source.width, frame.source.height}.contains(bounds)) {
            throw std::invalid_argument("The slice \"" + name + "\" reaches past the pixels its frame keeps in the atlas. Keep the slice inside the opaque pixels of the frame or export the atlas without trimming.");
        }

        if (center.width < 0.0F || center.height < 0.0F || !math::Rect2D{0.0F, 0.0F, bounds.width, bounds.height}.contains(center)) {
            throw std::invalid_argument("The center of the slice \"" + name + "\" must lie inside its bounds.");
        }

        const math::Rect2D source{frame.source.x - frame.offset.x + bounds.x, frame.source.y - frame.offset.y + bounds.y, bounds.width, bounds.height};
        const math::Insets borders{.left = center.x, .top = center.y, .right = bounds.width - center.getRight(), .bottom = bounds.height - center.getBottom()};
        atlas.slices.insert_or_assign(name, Slice{.source = source, .borders = borders});
    }

    for (const Document& tag : meta.value("frameTags", Document::array())) {
        const auto from = tag.at("from").get<std::size_t>();
        const auto to = tag.at("to").get<std::size_t>();
        if (from > to || to >= atlas.frameOrder.size()) {
            throw std::out_of_range("A frame tag refers to frames that do not exist.");
        }

        const Direction direction = readTagDirection(tag);
        SpriteAnimation2D animation{.texture = atlas.texture, .loop = readTagLoop(tag, direction)};
        for (std::size_t index = from; index <= to; ++index) {
            animation.frames.push_back(atlas.frames.at(atlas.frameOrder[index]));
        }

        if (direction == Direction::Reverse || direction == Direction::PingPongReverse) {
            std::reverse(animation.frames.begin(), animation.frames.end());
        }

        const std::string name = tag.at("name").get<std::string>();
        if (!atlas.animations.emplace(name, std::move(animation)).second) {
            throw std::invalid_argument("The atlas has the animation \"" + name + "\" twice.");
        }
    }

    return atlas;
}

std::string SpriteAtlas2D::imagePath(const Document& document) {
    return document.at("meta").at("image").get<std::string>();
}

bool SpriteAtlas2D::hasFrame(std::string_view name) const {
    return frames.contains(name);
}

const SpriteFrame2D& SpriteAtlas2D::getFrame(std::string_view name) const {
    const auto found = frames.find(name);
    if (found == frames.end()) {
        throw std::invalid_argument("The frame \"" + std::string(name) + "\" does not exist in this atlas.");
    }

    return found->second;
}

bool SpriteAtlas2D::hasAnimation(std::string_view name) const {
    return animations.contains(name);
}

const SpriteAnimation2D& SpriteAtlas2D::getAnimation(std::string_view name) const {
    const auto found = animations.find(name);
    if (found == animations.end()) {
        throw std::invalid_argument("The animation \"" + std::string(name) + "\" does not exist in this atlas.");
    }

    return found->second;
}

std::vector<std::string> SpriteAtlas2D::getAnimationNames() const {
    std::vector<std::string> names;
    for (const auto& [name, animation] : animations) {
        names.push_back(name);
    }

    return names;
}

bool SpriteAtlas2D::hasSlice(std::string_view name) const {
    return slices.contains(name);
}

const SpriteAtlas2D::Slice& SpriteAtlas2D::getSlice(std::string_view name) const {
    const auto found = slices.find(name);
    if (found == slices.end()) {
        throw std::invalid_argument("The slice \"" + std::string(name) + "\" does not exist in this atlas.");
    }

    return found->second;
}

std::vector<std::string> SpriteAtlas2D::getSliceNames() const {
    std::vector<std::string> names;
    for (const auto& [name, slice] : slices) {
        names.push_back(name);
    }

    return names;
}

SpriteAnimation2D SpriteAtlas2D::animationFromFrames(const std::vector<std::string>& names, float framesPerSecond, animation::Loop loop) const {
    if (names.empty() || framesPerSecond <= 0.0F) {
        throw std::invalid_argument("An atlas animation needs frames and a positive frame rate.");
    }

    SpriteAnimation2D animation{.texture = texture, .loop = loop};
    for (const std::string& name : names) {
        SpriteFrame2D copy = getFrame(name);
        copy.duration = 1.0F / framesPerSecond;
        animation.frames.push_back(copy);
    }

    return animation;
}

} // namespace haylen::animation2d
