// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `6d6703fe9c0367b8cb9250af500a2b2dadf6a8dbcf8cc9848571130d31324a6d`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.AnimatedBatches2D`, which calls the table of its provider. The animated batches, each a crowd of sprites of one texture that play animations of a shared set, such as villagers, bullets or coins, with their own time, speed and scale. One call moves the whole crowd, one call places its sprites from floats and one call draws them, so a crowd of thousands costs a plugin a few calls in each frame. The sprites count from 0, and removing one moves the sprites after it down. A batch lives until it is released or its owner ends, and for as long as a state graph player or a script holds it.
class AnimatedBatches2DClient final {
  public:
    // A number of a sprite that `writeFields` and `readFields` move. The frame that a sprite shows writes its size, its pivot and its source again.
    enum class Field : std::uint32_t {
        X,
        Y,
        Width,
        Height,
        Rotation,
        Tilt,
        PivotX,
        PivotY,
        Red,
        Green,
        Blue,
        Alpha,
        SourceX,
        SourceY,
        SourceWidth,
        SourceHeight,
        Texture,
        Data1,
        Data2,
        Data3,
        Data4,
    };

    // What a batch starts with, which is an atlas or a texture.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.Options";

        HaylenHandle atlas{};
        HaylenHandle texture{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DOptions toC(const Options& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.atlas = value.atlas;
            result.texture = value.texture;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics2DAnimatedBatches2DOptions& value) noexcept {
            Options result;
            result.atlas = value.atlas;
            result.texture = value.texture;
            result.next = value.header.next;
            return result;
        }
    };

    // An animation of a batch.
    struct Animation {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_ANIMATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.Animation";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DAnimation toC(const Animation& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DAnimation result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Animation fromC(const HaylenGraphics2DAnimatedBatches2DAnimation& value) noexcept {
            Animation result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // How a sprite of a batch plays and draws. A plugin starts from the sprite of `getDefaults` and changes what it needs.
    struct Sprite {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_SPRITE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.Sprite";

        std::string_view animation{};
        float speed{};
        haylen::math::Vec2 scale{};
        haylen::math::Vec2 position{};
        float rotation{};
        float tilt{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Color flash{0.0F, 0.0F, 0.0F, 0.0F};
        bool flipHorizontal{};
        bool flipVertical{};
        bool flipDiagonal{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DSprite toC(const Sprite& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DSprite result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.animation = haylen::core::ContractValues::toC(value.animation);
            result.speed = value.speed;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.tilt = value.tilt;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.flash = haylen::core::ContractValues::toC(value.flash);
            result.flipHorizontal = value.flipHorizontal;
            result.flipVertical = value.flipVertical;
            result.flipDiagonal = value.flipDiagonal;
            return result;
        }
        [[nodiscard]] static Sprite fromC(const HaylenGraphics2DAnimatedBatches2DSprite& value) noexcept {
            Sprite result;
            result.animation = haylen::core::ContractValues::fromC(value.animation);
            result.speed = value.speed;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.tilt = value.tilt;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.flash = haylen::core::ContractValues::fromC(value.flash);
            result.flipHorizontal = value.flipHorizontal;
            result.flipVertical = value.flipVertical;
            result.flipDiagonal = value.flipDiagonal;
            result.next = value.header.next;
            return result;
        }
    };

    // What a sprite of a batch shows.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.State";

        std::string_view animation{};
        std::uint32_t frame{};
        double time{};
        haylen::math::Rect2D source{};
        haylen::math::Vec2 size{};
        haylen::math::Vec2 pivot{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DState toC(const State& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.animation = haylen::core::ContractValues::toC(value.animation);
            result.frame = value.frame;
            result.time = value.time;
            result.source = haylen::core::ContractValues::toC(value.source);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.pivot = haylen::core::ContractValues::toC(value.pivot);
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenGraphics2DAnimatedBatches2DState& value) noexcept {
            State result;
            result.animation = haylen::core::ContractValues::fromC(value.animation);
            result.frame = value.frame;
            result.time = value.time;
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.pivot = haylen::core::ContractValues::fromC(value.pivot);
            result.next = value.header.next;
            return result;
        }
    };

    // The colors that the parts of a sprite take in a draw with a part mask, where white keeps a part as it is.
    struct PartColors {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_PART_COLORS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.PartColors";

        haylen::math::Color red{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Color green{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Color blue{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Color yellow{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DPartColors toC(const PartColors& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DPartColors result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.red = haylen::core::ContractValues::toC(value.red);
            result.green = haylen::core::ContractValues::toC(value.green);
            result.blue = haylen::core::ContractValues::toC(value.blue);
            result.yellow = haylen::core::ContractValues::toC(value.yellow);
            return result;
        }
        [[nodiscard]] static PartColors fromC(const HaylenGraphics2DAnimatedBatches2DPartColors& value) noexcept {
            PartColors result;
            result.red = haylen::core::ContractValues::fromC(value.red);
            result.green = haylen::core::ContractValues::fromC(value.green);
            result.blue = haylen::core::ContractValues::fromC(value.blue);
            result.yellow = haylen::core::ContractValues::fromC(value.yellow);
            result.next = value.header.next;
            return result;
        }
    };

    // How a batch draws in a canvas. A plugin starts from the values of `getDefaultDraw` and changes what it needs.
    struct Draw {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_DRAW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.Draw";

        std::int32_t layer{};
        float depth{};
        float sortOffset{};
        std::uint32_t sortId{};
        std::uint32_t visibility{};
        DrawLists2DClient::Blend blend{};
        HaylenHandle material{};
        HaylenHandle partMask{};
        HaylenHandle normalMap{};
        float specular{};
        float shininess{};
        float emission{};
        std::uint32_t lightMask{};
        bool unshaded{};
        float distortion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DDraw toC(const Draw& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DDraw result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.layer = value.layer;
            result.depth = value.depth;
            result.sortOffset = value.sortOffset;
            result.sortId = value.sortId;
            result.visibility = value.visibility;
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.material = value.material;
            result.partMask = value.partMask;
            result.normalMap = value.normalMap;
            result.specular = value.specular;
            result.shininess = value.shininess;
            result.emission = value.emission;
            result.lightMask = value.lightMask;
            result.unshaded = value.unshaded;
            result.distortion = value.distortion;
            return result;
        }
        [[nodiscard]] static Draw fromC(const HaylenGraphics2DAnimatedBatches2DDraw& value) noexcept {
            Draw result;
            result.layer = value.layer;
            result.depth = value.depth;
            result.sortOffset = value.sortOffset;
            result.sortId = value.sortId;
            result.visibility = value.visibility;
            result.blend = static_cast<DrawLists2DClient::Blend>(value.blend);
            result.material = value.material;
            result.partMask = value.partMask;
            result.normalMap = value.normalMap;
            result.specular = value.specular;
            result.shininess = value.shininess;
            result.emission = value.emission;
            result.lightMask = value.lightMask;
            result.unshaded = value.unshaded;
            result.distortion = value.distortion;
            result.next = value.header.next;
            return result;
        }
    };

    // The sprites whose animation ended.
    struct Completed {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_COMPLETED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.AnimatedBatches2D.Completed";

        std::span<const uint32_t> sprites{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DAnimatedBatches2DCompleted toC(const Completed& value) noexcept {
            HaylenGraphics2DAnimatedBatches2DCompleted result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sprites = value.sprites.data();
            result.spritesCount = value.sprites.size();
            return result;
        }
        [[nodiscard]] static Completed fromC(const HaylenGraphics2DAnimatedBatches2DCompleted& value) noexcept {
            Completed result;
            result.sprites = value.spritesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.sprites, value.spritesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.AnimatedBatches2D";

    AnimatedBatches2DClient() = default;
    explicit AnimatedBatches2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DAnimatedBatches2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] AnimatedBatches2DClient::Sprite getDefaults() const noexcept {
        HaylenGraphics2DAnimatedBatches2DSprite result{};
        table->getDefaults(self, &result);
        return AnimatedBatches2DClient::Sprite::fromC(result);
    }

    [[nodiscard]] AnimatedBatches2DClient::Draw getDefaultDraw() const noexcept {
        HaylenGraphics2DAnimatedBatches2DDraw result{};
        table->getDefaultDraw(self, &result);
        return AnimatedBatches2DClient::Draw::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const AnimatedBatches2DClient::Options& options) const {
        const HaylenGraphics2DAnimatedBatches2DOptions optionsValue = AnimatedBatches2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void addAnimation(HaylenHandle batch, std::string_view name, HaylenHandle atlas, std::string_view animation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addAnimation(self, batch, haylen::core::ContractValues::toC(name), atlas, haylen::core::ContractValues::toC(animation), failure.getError());
        failure.check(code, kName, "addAnimation");
    }

    void getAnimations(HaylenHandle batch, HaylenSink animations) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAnimations(self, batch, animations, failure.getError());
        failure.check(code, kName, "getAnimations");
    }

    void reserve(HaylenHandle batch, std::uint32_t count) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reserve(self, batch, count, failure.getError());
        failure.check(code, kName, "reserve");
    }

    [[nodiscard]] std::uint32_t add(HaylenHandle batch, const AnimatedBatches2DClient::Sprite& sprite, std::uint32_t count) const {
        const HaylenGraphics2DAnimatedBatches2DSprite spriteValue = AnimatedBatches2DClient::Sprite::toC(sprite);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, batch, &spriteValue, count, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void set(HaylenHandle batch, std::uint32_t sprite, const AnimatedBatches2DClient::Sprite& value) const {
        const HaylenGraphics2DAnimatedBatches2DSprite valueValue = AnimatedBatches2DClient::Sprite::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, batch, sprite, &valueValue, failure.getError());
        failure.check(code, kName, "set");
    }

    [[nodiscard]] AnimatedBatches2DClient::Sprite get(HaylenHandle batch, std::uint32_t sprite) const {
        HaylenGraphics2DAnimatedBatches2DSprite result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->get(self, batch, sprite, &result, failure.getError());
        failure.check(code, kName, "get");
        return AnimatedBatches2DClient::Sprite::fromC(result);
    }

    [[nodiscard]] AnimatedBatches2DClient::State getState(HaylenHandle batch, std::uint32_t sprite) const {
        HaylenGraphics2DAnimatedBatches2DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, batch, sprite, &result, failure.getError());
        failure.check(code, kName, "getState");
        return AnimatedBatches2DClient::State::fromC(result);
    }

    [[nodiscard]] std::uint32_t getCount(HaylenHandle batch) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCount(self, batch, &result, failure.getError());
        failure.check(code, kName, "getCount");
        return result;
    }

    void remove(HaylenHandle batch, std::span<const uint32_t> sprites) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, batch, sprites.data(), sprites.size(), failure.getError());
        failure.check(code, kName, "remove");
    }

    void clear(HaylenHandle batch) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, batch, failure.getError());
        failure.check(code, kName, "clear");
    }

    void writeFields(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeFields(self, batch, fields.data(), fields.size(), first, values, failure.getError());
        failure.check(code, kName, "writeFields");
    }

    void readFields(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFields(self, batch, fields.data(), fields.size(), first, values, failure.getError());
        failure.check(code, kName, "readFields");
    }

    void setSpeeds(HaylenHandle batch, std::uint32_t first, std::span<const float> speeds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSpeeds(self, batch, first, speeds.data(), speeds.size(), failure.getError());
        failure.check(code, kName, "setSpeeds");
    }

    void setScales(HaylenHandle batch, std::uint32_t first, std::span<const HaylenVec2> scales) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setScales(self, batch, first, scales.data(), scales.size(), failure.getError());
        failure.check(code, kName, "setScales");
    }

    void setPartColors(HaylenHandle batch, std::uint32_t first, std::span<const HaylenGraphics2DAnimatedBatches2DPartColors> colors) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPartColors(self, batch, first, colors.data(), colors.size(), failure.getError());
        failure.check(code, kName, "setPartColors");
    }

    void play(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, batch, sprites.data(), sprites.size(), haylen::core::ContractValues::toC(animation), failure.getError());
        failure.check(code, kName, "play");
    }

    void restart(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restart(self, batch, sprites.data(), sprites.size(), haylen::core::ContractValues::toC(animation), failure.getError());
        failure.check(code, kName, "restart");
    }

    void seek(HaylenHandle batch, std::uint32_t first, std::span<const double> times) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->seek(self, batch, first, times.data(), times.size(), failure.getError());
        failure.check(code, kName, "seek");
    }

    void update(HaylenHandle batch, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, batch, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    void step(HaylenHandle batch, std::uint32_t ticks) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->step(self, batch, ticks, failure.getError());
        failure.check(code, kName, "step");
    }

    void listen(HaylenHandle batch, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, batch, heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    void draw(HaylenHandle batch, const AnimatedBatches2DClient::Draw& options) const {
        const HaylenGraphics2DAnimatedBatches2DDraw optionsValue = AnimatedBatches2DClient::Draw::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->draw(self, batch, &optionsValue, failure.getError());
        failure.check(code, kName, "draw");
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(HaylenHandle batch, std::uint32_t sprite, HaylenHandle graph, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeStateGraphPlayer(self, batch, sprite, graph, owner, &result, failure.getError());
        failure.check(code, kName, "makeStateGraphPlayer");
        return result;
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle batch, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTexture(self, batch, owner, &result, failure.getError());
        failure.check(code, kName, "getTexture");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle batch) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, batch, &result, failure.getError());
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

    void release(HaylenHandle batch) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, batch, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphics2DAnimatedBatches2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::AnimatedBatches2DClient::Field> : EnumTable<haylen::graphics2d::AnimatedBatches2DClient::Field> {
    static constexpr std::array<Entry, 21> kNames{{{"x", Value::X}, {"y", Value::Y}, {"width", Value::Width}, {"height", Value::Height}, {"rotation", Value::Rotation}, {"tilt", Value::Tilt}, {"pivotX", Value::PivotX}, {"pivotY", Value::PivotY}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}, {"alpha", Value::Alpha}, {"sourceX", Value::SourceX}, {"sourceY", Value::SourceY}, {"sourceWidth", Value::SourceWidth}, {"sourceHeight", Value::SourceHeight}, {"texture", Value::Texture}, {"data1", Value::Data1}, {"data2", Value::Data2}, {"data3", Value::Data3}, {"data4", Value::Data4}}};
};

} // namespace haylen::core
