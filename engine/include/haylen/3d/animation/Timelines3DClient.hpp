// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `4c2c48caa589be5bb83d66d26f06707d6ba958b25dd9ab9bb4520d6ae0ce92ff`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/animation/Interpolation.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.Timelines3D`, which calls the table of its provider. The timelines of cinema scenes that plugins make while the app runs, such as those of an editor of cutscenes or of a player of another format, and those of the files that the app loads, whose content plugins read. A timeline holds the clips that the animators of nodes show, the cuts between cameras, the sounds, the events and the keys of properties over the time of the scene, checked once, and any number of players share it. It lives until it is released or its owner ends, and for as long as a player or a script holds it.
class Timelines3DClient final {
  public:
    // What a timeline is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Options";

        std::string_view document{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DOptions toC(const Options& value) noexcept {
            HaylenAnimation3DTimelines3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.document = haylen::core::ContractValues::toC(value.document);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation3DTimelines3DOptions& value) noexcept {
            Options result;
            result.document = haylen::core::ContractValues::fromC(value.document);
            result.next = value.header.next;
            return result;
        }
    };

    // What a timeline is.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Info";

        std::string_view name{};
        float duration{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DInfo toC(const Info& value) noexcept {
            HaylenAnimation3DTimelines3DInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.duration = value.duration;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenAnimation3DTimelines3DInfo& value) noexcept {
            Info result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.duration = value.duration;
            result.next = value.header.next;
            return result;
        }
    };

    // A stretch of a timeline in which the animator of a node shows a clip.
    struct Clip {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_CLIP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Clip";

        std::string_view node{};
        float start{};
        float duration{};
        std::string_view clip{};
        float offset{};
        float speed{};
        std::string_view ease{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DClip toC(const Clip& value) noexcept {
            HaylenAnimation3DTimelines3DClip result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.node = haylen::core::ContractValues::toC(value.node);
            result.start = value.start;
            result.duration = value.duration;
            result.clip = haylen::core::ContractValues::toC(value.clip);
            result.offset = value.offset;
            result.speed = value.speed;
            result.ease = haylen::core::ContractValues::toC(value.ease);
            return result;
        }
        [[nodiscard]] static Clip fromC(const HaylenAnimation3DTimelines3DClip& value) noexcept {
            Clip result;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.start = value.start;
            result.duration = value.duration;
            result.clip = haylen::core::ContractValues::fromC(value.clip);
            result.offset = value.offset;
            result.speed = value.speed;
            result.ease = haylen::core::ContractValues::fromC(value.ease);
            result.next = value.header.next;
            return result;
        }
    };

    // A cut of a timeline to a camera, which it shows until the next cut.
    struct Camera {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_CAMERA_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Camera";

        float time{};
        std::string_view node{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DCamera toC(const Camera& value) noexcept {
            HaylenAnimation3DTimelines3DCamera result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.node = haylen::core::ContractValues::toC(value.node);
            return result;
        }
        [[nodiscard]] static Camera fromC(const HaylenAnimation3DTimelines3DCamera& value) noexcept {
            Camera result;
            result.time = value.time;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.next = value.header.next;
            return result;
        }
    };

    // A stretch of a timeline in which the sound of a node plays.
    struct Sound {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_SOUND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Sound";

        std::string_view node{};
        float start{};
        float duration{};
        std::string_view sound{};
        float offset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DSound toC(const Sound& value) noexcept {
            HaylenAnimation3DTimelines3DSound result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.node = haylen::core::ContractValues::toC(value.node);
            result.start = value.start;
            result.duration = value.duration;
            result.sound = haylen::core::ContractValues::toC(value.sound);
            result.offset = value.offset;
            return result;
        }
        [[nodiscard]] static Sound fromC(const HaylenAnimation3DTimelines3DSound& value) noexcept {
            Sound result;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.start = value.start;
            result.duration = value.duration;
            result.sound = haylen::core::ContractValues::fromC(value.sound);
            result.offset = value.offset;
            result.next = value.header.next;
            return result;
        }
    };

    // A moment that a timeline reports as it passes it.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Event";

        float time{};
        std::string_view name{};
        std::string_view data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DEvent toC(const Event& value) noexcept {
            HaylenAnimation3DTimelines3DEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenAnimation3DTimelines3DEvent& value) noexcept {
            Event result;
            result.time = value.time;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // A value of a node that a timeline moves.
    struct Property {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_PROPERTY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Property";

        std::string_view node{};
        std::string_view component{};
        std::string_view property{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DProperty toC(const Property& value) noexcept {
            HaylenAnimation3DTimelines3DProperty result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.node = haylen::core::ContractValues::toC(value.node);
            result.component = haylen::core::ContractValues::toC(value.component);
            result.property = haylen::core::ContractValues::toC(value.property);
            return result;
        }
        [[nodiscard]] static Property fromC(const HaylenAnimation3DTimelines3DProperty& value) noexcept {
            Property result;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.component = haylen::core::ContractValues::fromC(value.component);
            result.property = haylen::core::ContractValues::fromC(value.property);
            result.next = value.header.next;
            return result;
        }
    };

    // A value of a property at a time.
    struct Key {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_TIMELINES3D_KEY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Timelines3D.Key";

        float time{};
        std::string_view value{};
        haylen::animation::Interpolation interpolation{};
        std::string_view ease{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DKey toC(const Key& value) noexcept {
            HaylenAnimation3DTimelines3DKey result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.value = haylen::core::ContractValues::toC(value.value);
            result.interpolation = static_cast<std::uint32_t>(value.interpolation);
            result.ease = haylen::core::ContractValues::toC(value.ease);
            return result;
        }
        [[nodiscard]] static Key fromC(const HaylenAnimation3DTimelines3DKey& value) noexcept {
            Key result;
            result.time = value.time;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.interpolation = static_cast<haylen::animation::Interpolation>(value.interpolation);
            result.ease = haylen::core::ContractValues::fromC(value.ease);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.Timelines3D";

    Timelines3DClient() = default;
    explicit Timelines3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DTimelines3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Timelines3DClient::Options& options) const {
        const HaylenAnimation3DTimelines3DOptions optionsValue = Timelines3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void replace(HaylenHandle timeline, const Timelines3DClient::Options& options) const {
        const HaylenAnimation3DTimelines3DOptions optionsValue = Timelines3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replace(self, timeline, &optionsValue, failure.getError());
        failure.check(code, kName, "replace");
    }

    [[nodiscard]] Timelines3DClient::Info getInfo(HaylenHandle timeline) const {
        HaylenAnimation3DTimelines3DInfo result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInfo(self, timeline, &result, failure.getError());
        failure.check(code, kName, "getInfo");
        return Timelines3DClient::Info::fromC(result);
    }

    void getClips(HaylenHandle timeline, HaylenSink clips) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getClips(self, timeline, clips, failure.getError());
        failure.check(code, kName, "getClips");
    }

    void getCameras(HaylenHandle timeline, HaylenSink cameras) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCameras(self, timeline, cameras, failure.getError());
        failure.check(code, kName, "getCameras");
    }

    void getSounds(HaylenHandle timeline, HaylenSink sounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSounds(self, timeline, sounds, failure.getError());
        failure.check(code, kName, "getSounds");
    }

    void getEvents(HaylenHandle timeline, HaylenSink events) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getEvents(self, timeline, events, failure.getError());
        failure.check(code, kName, "getEvents");
    }

    void getProperties(HaylenHandle timeline, HaylenSink properties) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getProperties(self, timeline, properties, failure.getError());
        failure.check(code, kName, "getProperties");
    }

    void getKeys(HaylenHandle timeline, std::uint32_t property, HaylenSink keys) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getKeys(self, timeline, property, keys, failure.getError());
        failure.check(code, kName, "getKeys");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle timeline) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, timeline, &result, failure.getError());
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

    void release(HaylenHandle timeline) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, timeline, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimation3DTimelines3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d
