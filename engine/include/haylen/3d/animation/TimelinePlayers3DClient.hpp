// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `ed5af9ba4a38e2b6c0f238549b594d5c0524f64157755acba12cb0aad7c44fc6`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.TimelinePlayers3D`, which calls the table of its provider. The players of timelines, each of which plays one timeline on the nodes under a root: it shows the clips of the animators, moves the properties, plays the sounds, tells the camera of the moment and reports the events. A player moves only when `update` moves it, once in each update of the game. It lives until it is released or its owner ends, and for as long as a script holds it.
class TimelinePlayers3DClient final {
  public:
    // What a player reports.
    enum class Event : std::uint32_t {
        Event,
        Complete,
        CameraCut,
    };

    // What a player plays and where it starts. It plays once at the speed 1 until `setLoop` and `setSpeed` say otherwise.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.TimelinePlayers3D.Options";

        HaylenHandle timeline{};
        std::uint64_t tree{};
        std::uint64_t root{};
        float time{};
        bool paused{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelinePlayers3DOptions toC(const Options& value) noexcept {
            HaylenAnimation3DTimelinePlayers3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.timeline = value.timeline;
            result.tree = value.tree;
            result.root = value.root;
            result.time = value.time;
            result.paused = value.paused;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation3DTimelinePlayers3DOptions& value) noexcept {
            Options result;
            result.timeline = value.timeline;
            result.tree = value.tree;
            result.root = value.root;
            result.time = value.time;
            result.paused = value.paused;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a player stands.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.TimelinePlayers3D.State";

        std::string_view name{};
        float duration{};
        float time{};
        float speed{};
        haylen::animation::Loop loop{};
        bool paused{};
        bool finished{};
        std::uint64_t camera{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelinePlayers3DState toC(const State& value) noexcept {
            HaylenAnimation3DTimelinePlayers3DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.duration = value.duration;
            result.time = value.time;
            result.speed = value.speed;
            result.loop = static_cast<std::uint32_t>(value.loop);
            result.paused = value.paused;
            result.finished = value.finished;
            result.camera = value.camera;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenAnimation3DTimelinePlayers3DState& value) noexcept {
            State result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.duration = value.duration;
            result.time = value.time;
            result.speed = value.speed;
            result.loop = static_cast<haylen::animation::Loop>(value.loop);
            result.paused = value.paused;
            result.finished = value.finished;
            result.camera = value.camera;
            result.next = value.header.next;
            return result;
        }
    };

    // What a listener of a player hears.
    struct Moment {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_MOMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.TimelinePlayers3D.Moment";

        TimelinePlayers3DClient::Event event{};
        std::string_view name{};
        float time{};
        haylen::core::Variant data{};
        std::uint64_t camera{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelinePlayers3DMoment toC(const Moment& value) {
            HaylenAnimation3DTimelinePlayers3DMoment result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.event = static_cast<std::uint32_t>(value.event);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.time = value.time;
            result.data = haylen::core::ContractValues::toC(value.data);
            result.camera = value.camera;
            return result;
        }
        [[nodiscard]] static Moment fromC(const HaylenAnimation3DTimelinePlayers3DMoment& value) {
            Moment result;
            result.event = static_cast<TimelinePlayers3DClient::Event>(value.event);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.time = value.time;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.camera = value.camera;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.TimelinePlayers3D";

    TimelinePlayers3DClient() = default;
    explicit TimelinePlayers3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DTimelinePlayers3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TimelinePlayers3DClient::Options& options) const {
        const HaylenAnimation3DTimelinePlayers3DOptions optionsValue = TimelinePlayers3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void play(HaylenHandle player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, player, failure.getError());
        failure.check(code, kName, "play");
    }

    void pause(HaylenHandle player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, player, failure.getError());
        failure.check(code, kName, "pause");
    }

    void stop(HaylenHandle player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stop(self, player, failure.getError());
        failure.check(code, kName, "stop");
    }

    void setTime(HaylenHandle player, float time) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTime(self, player, time, failure.getError());
        failure.check(code, kName, "setTime");
    }

    void setSpeed(HaylenHandle player, float speed) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSpeed(self, player, speed, failure.getError());
        failure.check(code, kName, "setSpeed");
    }

    void setLoop(HaylenHandle player, haylen::animation::Loop loop) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLoop(self, player, static_cast<std::uint32_t>(loop), failure.getError());
        failure.check(code, kName, "setLoop");
    }

    void update(HaylenHandle player, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, player, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] TimelinePlayers3DClient::State getState(HaylenHandle player) const {
        HaylenAnimation3DTimelinePlayers3DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, player, &result, failure.getError());
        failure.check(code, kName, "getState");
        return TimelinePlayers3DClient::State::fromC(result);
    }

    void listen(HaylenHandle player, TimelinePlayers3DClient::Event event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, player, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle player) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, player, &result, failure.getError());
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

    void release(HaylenHandle player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, player, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimation3DTimelinePlayers3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d

namespace haylen::core {

template <> struct EnumNames<haylen::animation3d::TimelinePlayers3DClient::Event> : EnumTable<haylen::animation3d::TimelinePlayers3DClient::Event> {
    static constexpr std::array<Entry, 3> kNames{{{"event", Value::Event}, {"complete", Value::Complete}, {"cameraCut", Value::CameraCut}}};
};

} // namespace haylen::core
