// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `093be2b17b5be861b88faf2fe2dbdd18c0ae6d700e1fc411bd44985fc6de873d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The client of the service `haylen.animation2d.SpriteAtlases2D`, which calls the table of its provider. The sprite atlases that plugins make while the app runs, such as the sheet of an editor or the frames that a plugin paints, and those of the files that the app loads. An atlas names the frames of one texture and the animations that play them, and it stays as it was made. It lives until it is released or its owner ends, and for as long as a skeleton or a script holds it.
class SpriteAtlases2DClient final {
  public:
    // A named area of a frame, such as a hitbox.
    struct Box {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_BOX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAtlases2D.Box";

        std::string_view name{};
        haylen::math::Rect2D area{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAtlases2DBox toC(const Box& value) noexcept {
            HaylenAnimation2DSpriteAtlases2DBox result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.area = haylen::core::ContractValues::toC(value.area);
            return result;
        }
        [[nodiscard]] static Box fromC(const HaylenAnimation2DSpriteAtlases2DBox& value) noexcept {
            Box result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.next = value.header.next;
            return result;
        }
    };

    // A named place in a frame, such as a hand or a muzzle.
    struct Point {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAtlases2D.Point";

        std::string_view name{};
        haylen::math::Vec2 position{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAtlases2DPoint toC(const Point& value) noexcept {
            HaylenAnimation2DSpriteAtlases2DPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.position = haylen::core::ContractValues::toC(value.position);
            return result;
        }
        [[nodiscard]] static Point fromC(const HaylenAnimation2DSpriteAtlases2DPoint& value) noexcept {
            Point result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.next = value.header.next;
            return result;
        }
    };

    // One picture of the texture.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAtlases2D.Frame";

        std::string_view name{};
        haylen::math::Rect2D source{};
        haylen::math::Vec2 offset{};
        haylen::math::Vec2 originalSize{};
        float duration{};
        std::uint32_t ticks{};
        bool hasPivot{};
        haylen::math::Vec2 pivot{};
        std::span<const HaylenAnimation2DSpriteAtlases2DBox> boxes{};
        std::span<const HaylenAnimation2DSpriteAtlases2DPoint> points{};
        std::span<const HaylenString> events{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAtlases2DFrame toC(const Frame& value) noexcept {
            HaylenAnimation2DSpriteAtlases2DFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.source = haylen::core::ContractValues::toC(value.source);
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.originalSize = haylen::core::ContractValues::toC(value.originalSize);
            result.duration = value.duration;
            result.ticks = value.ticks;
            result.hasPivot = value.hasPivot;
            result.pivot = haylen::core::ContractValues::toC(value.pivot);
            result.boxes = value.boxes.data();
            result.boxesCount = value.boxes.size();
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.events = value.events.data();
            result.eventsCount = value.events.size();
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenAnimation2DSpriteAtlases2DFrame& value) noexcept {
            Frame result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.originalSize = haylen::core::ContractValues::fromC(value.originalSize);
            result.duration = value.duration;
            result.ticks = value.ticks;
            result.hasPivot = value.hasPivot;
            result.pivot = haylen::core::ContractValues::fromC(value.pivot);
            result.boxes = value.boxesCount == 0 ? std::span<const HaylenAnimation2DSpriteAtlases2DBox>() : std::span<const HaylenAnimation2DSpriteAtlases2DBox>(value.boxes, value.boxesCount);
            result.points = value.pointsCount == 0 ? std::span<const HaylenAnimation2DSpriteAtlases2DPoint>() : std::span<const HaylenAnimation2DSpriteAtlases2DPoint>(value.points, value.pointsCount);
            result.events = value.eventsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.events, value.eventsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An animation over frames of the atlas.
    struct Animation {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_ANIMATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAtlases2D.Animation";

        std::string_view name{};
        std::span<const HaylenString> frames{};
        float framesPerSecond{};
        haylen::animation::Loop loop{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAtlases2DAnimation toC(const Animation& value) noexcept {
            HaylenAnimation2DSpriteAtlases2DAnimation result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.frames = value.frames.data();
            result.framesCount = value.frames.size();
            result.framesPerSecond = value.framesPerSecond;
            result.loop = static_cast<std::uint32_t>(value.loop);
            return result;
        }
        [[nodiscard]] static Animation fromC(const HaylenAnimation2DSpriteAtlases2DAnimation& value) noexcept {
            Animation result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.frames = value.framesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.frames, value.framesCount);
            result.framesPerSecond = value.framesPerSecond;
            result.loop = static_cast<haylen::animation::Loop>(value.loop);
            result.next = value.header.next;
            return result;
        }
    };

    // What an atlas is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAtlases2D.Options";

        HaylenHandle texture{};
        std::span<const HaylenAnimation2DSpriteAtlases2DFrame> frames{};
        std::span<const HaylenAnimation2DSpriteAtlases2DAnimation> animations{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAtlases2DOptions toC(const Options& value) noexcept {
            HaylenAnimation2DSpriteAtlases2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.texture = value.texture;
            result.frames = value.frames.data();
            result.framesCount = value.frames.size();
            result.animations = value.animations.data();
            result.animationsCount = value.animations.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation2DSpriteAtlases2DOptions& value) noexcept {
            Options result;
            result.texture = value.texture;
            result.frames = value.framesCount == 0 ? std::span<const HaylenAnimation2DSpriteAtlases2DFrame>() : std::span<const HaylenAnimation2DSpriteAtlases2DFrame>(value.frames, value.framesCount);
            result.animations = value.animationsCount == 0 ? std::span<const HaylenAnimation2DSpriteAtlases2DAnimation>() : std::span<const HaylenAnimation2DSpriteAtlases2DAnimation>(value.animations, value.animationsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation2d.SpriteAtlases2D";

    SpriteAtlases2DClient() = default;
    explicit SpriteAtlases2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DSpriteAtlases2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SpriteAtlases2DClient::Options& options) const {
        const HaylenAnimation2DSpriteAtlases2DOptions optionsValue = SpriteAtlases2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle atlas) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, atlas, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle atlas) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, atlas, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimation2DSpriteAtlases2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d
