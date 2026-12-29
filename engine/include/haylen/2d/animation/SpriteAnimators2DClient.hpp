// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `9a6fe299bb189ca0696c0ec82a3102ed8ee08298ef716e0f7a38fbefa3244a45`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The client of the service `haylen.animation2d.SpriteAnimators2D`, which calls the table of its provider. The sprite animators, each of which plays named sprite animations and tells the frame that shows, such as the walk of a character of frames or an explosion. An animator moves only when `update` or `step` moves it, and `show` puts its frame on the sprite of a node, while a plugin that draws by itself reads the frame with `getFrame`. It lives until it is released or its owner ends, and for as long as a state graph player or a script holds it.
class SpriteAnimators2DClient final {
  public:
    // What an animator reports.
    enum class Event : std::uint32_t {
        Frame,
        Event,
        Complete,
    };

    // What an animator starts with.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAnimators2D.Options";

        HaylenHandle atlas{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAnimators2DOptions toC(const Options& value) noexcept {
            HaylenAnimation2DSpriteAnimators2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.atlas = value.atlas;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation2DSpriteAnimators2DOptions& value) noexcept {
            Options result;
            result.atlas = value.atlas;
            result.next = value.header.next;
            return result;
        }
    };

    // What an animator plays.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAnimators2D.State";

        std::string_view current{};
        std::uint32_t frame{};
        double time{};
        bool playing{};
        bool finished{};
        std::uint32_t queuedCount{};
        float speed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAnimators2DState toC(const State& value) noexcept {
            HaylenAnimation2DSpriteAnimators2DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.current = haylen::core::ContractValues::toC(value.current);
            result.frame = value.frame;
            result.time = value.time;
            result.playing = value.playing;
            result.finished = value.finished;
            result.queuedCount = value.queuedCount;
            result.speed = value.speed;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenAnimation2DSpriteAnimators2DState& value) noexcept {
            State result;
            result.current = haylen::core::ContractValues::fromC(value.current);
            result.frame = value.frame;
            result.time = value.time;
            result.playing = value.playing;
            result.finished = value.finished;
            result.queuedCount = value.queuedCount;
            result.speed = value.speed;
            result.next = value.header.next;
            return result;
        }
    };

    // The frame that an animator shows.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAnimators2D.Frame";

        haylen::math::Rect2D source{};
        haylen::math::Vec2 pivot{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAnimators2DFrame toC(const Frame& value) noexcept {
            HaylenAnimation2DSpriteAnimators2DFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.source = haylen::core::ContractValues::toC(value.source);
            result.pivot = haylen::core::ContractValues::toC(value.pivot);
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenAnimation2DSpriteAnimators2DFrame& value) noexcept {
            Frame result;
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.pivot = haylen::core::ContractValues::fromC(value.pivot);
            result.next = value.header.next;
            return result;
        }
    };

    // A named area of the frame that shows, such as a hitbox.
    struct Box {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_BOX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAnimators2D.Box";

        std::string_view name{};
        haylen::math::Rect2D area{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAnimators2DBox toC(const Box& value) noexcept {
            HaylenAnimation2DSpriteAnimators2DBox result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.area = haylen::core::ContractValues::toC(value.area);
            return result;
        }
        [[nodiscard]] static Box fromC(const HaylenAnimation2DSpriteAnimators2DBox& value) noexcept {
            Box result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.next = value.header.next;
            return result;
        }
    };

    // A named place in the frame that shows, such as a hand or a muzzle.
    struct Point {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAnimators2D.Point";

        std::string_view name{};
        haylen::math::Vec2 position{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAnimators2DPoint toC(const Point& value) noexcept {
            HaylenAnimation2DSpriteAnimators2DPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.position = haylen::core::ContractValues::toC(value.position);
            return result;
        }
        [[nodiscard]] static Point fromC(const HaylenAnimation2DSpriteAnimators2DPoint& value) noexcept {
            Point result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.next = value.header.next;
            return result;
        }
    };

    // What a listener of an animator hears.
    struct Moment {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_MOMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.SpriteAnimators2D.Moment";

        SpriteAnimators2DClient::Event event{};
        std::string_view name{};
        double time{};
        std::uint32_t frame{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSpriteAnimators2DMoment toC(const Moment& value) noexcept {
            HaylenAnimation2DSpriteAnimators2DMoment result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.event = static_cast<std::uint32_t>(value.event);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.time = value.time;
            result.frame = value.frame;
            return result;
        }
        [[nodiscard]] static Moment fromC(const HaylenAnimation2DSpriteAnimators2DMoment& value) noexcept {
            Moment result;
            result.event = static_cast<SpriteAnimators2DClient::Event>(value.event);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.time = value.time;
            result.frame = value.frame;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation2d.SpriteAnimators2D";

    SpriteAnimators2DClient() = default;
    explicit SpriteAnimators2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DSpriteAnimators2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SpriteAnimators2DClient::Options& options) const {
        const HaylenAnimation2DSpriteAnimators2DOptions optionsValue = SpriteAnimators2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void add(HaylenHandle animator, std::string_view name, HaylenHandle atlas, std::string_view animation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, animator, haylen::core::ContractValues::toC(name), atlas, haylen::core::ContractValues::toC(animation), failure.getError());
        failure.check(code, kName, "add");
    }

    void play(HaylenHandle animator, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, animator, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "play");
    }

    void restart(HaylenHandle animator, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restart(self, animator, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "restart");
    }

    void queue(HaylenHandle animator, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queue(self, animator, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "queue");
    }

    void clearQueue(HaylenHandle animator) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearQueue(self, animator, failure.getError());
        failure.check(code, kName, "clearQueue");
    }

    void pause(HaylenHandle animator) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, animator, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle animator) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, animator, failure.getError());
        failure.check(code, kName, "resume");
    }

    void setTime(HaylenHandle animator, double time) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTime(self, animator, time, failure.getError());
        failure.check(code, kName, "setTime");
    }

    void setSpeed(HaylenHandle animator, float speed) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSpeed(self, animator, speed, failure.getError());
        failure.check(code, kName, "setSpeed");
    }

    void setPivot(HaylenHandle animator, haylen::math::Vec2 pivot) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPivot(self, animator, haylen::core::ContractValues::toC(pivot), failure.getError());
        failure.check(code, kName, "setPivot");
    }

    void update(HaylenHandle animator, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, animator, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    void step(HaylenHandle animator, std::uint32_t ticks) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->step(self, animator, ticks, failure.getError());
        failure.check(code, kName, "step");
    }

    [[nodiscard]] SpriteAnimators2DClient::State getState(HaylenHandle animator) const {
        HaylenAnimation2DSpriteAnimators2DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, animator, &result, failure.getError());
        failure.check(code, kName, "getState");
        return SpriteAnimators2DClient::State::fromC(result);
    }

    void show(HaylenHandle animator, std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, animator, tree, node, failure.getError());
        failure.check(code, kName, "show");
    }

    [[nodiscard]] SpriteAnimators2DClient::Frame getFrame(HaylenHandle animator) const {
        HaylenAnimation2DSpriteAnimators2DFrame result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFrame(self, animator, &result, failure.getError());
        failure.check(code, kName, "getFrame");
        return SpriteAnimators2DClient::Frame::fromC(result);
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle animator, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTexture(self, animator, owner, &result, failure.getError());
        failure.check(code, kName, "getTexture");
        return result;
    }

    void getBoxes(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink boxes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBoxes(self, animator, tree, node, boxes, failure.getError());
        failure.check(code, kName, "getBoxes");
    }

    void getPoints(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink points) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPoints(self, animator, tree, node, points, failure.getError());
        failure.check(code, kName, "getPoints");
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(HaylenHandle animator, HaylenHandle graph, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeStateGraphPlayer(self, animator, graph, owner, &result, failure.getError());
        failure.check(code, kName, "makeStateGraphPlayer");
        return result;
    }

    void listen(HaylenHandle animator, SpriteAnimators2DClient::Event event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, animator, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle animator) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, animator, &result, failure.getError());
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

    void release(HaylenHandle animator) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, animator, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimation2DSpriteAnimators2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d

namespace haylen::core {

template <> struct EnumNames<haylen::animation2d::SpriteAnimators2DClient::Event> : EnumTable<haylen::animation2d::SpriteAnimators2DClient::Event> {
    static constexpr std::array<Entry, 3> kNames{{{"frame", Value::Frame}, {"event", Value::Event}, {"complete", Value::Complete}}};
};

} // namespace haylen::core
