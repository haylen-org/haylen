// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `41748ecd1861a864166fb239a5bf15366a3518ed913d454fbe270877741e2185`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/Interpolation.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.Clips3D`, which calls the table of its provider. The 3D clips that plugins make while the app runs, such as the take of a motion capture, the face that a voice drives or the step that a motion matcher picks, and those of the files that the app loads. A clip holds the tracks that move the bones of a skeleton and the properties of nodes over time, with named events, and it stays as it was made, so many animators share it. It lives until it is released or its owner ends, and for as long as an animator or a script holds it.
class Clips3DClient final {
  public:
    // What a key of a track holds, with the floats of one value.
    enum class KeyType : std::uint32_t {
        Number,
        Vec2,
        Vec3,
        Vec4,
        Quat,
        Color,
        Weights,
        Boolean,
        String,
    };

    // The keys of one property of one target.
    struct Track {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_CLIPS3D_TRACK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Clips3D.Track";

        std::string_view target{};
        std::string_view property{};
        Clips3DClient::KeyType type{};
        haylen::animation::Interpolation interpolation{};
        std::span<const float> times{};
        std::span<const float> values{};
        std::span<const float> handles{};
        std::span<const HaylenString> strings{};
        bool limits{};
        float min{};
        float max{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DClips3DTrack toC(const Track& value) noexcept {
            HaylenAnimation3DClips3DTrack result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.target = haylen::core::ContractValues::toC(value.target);
            result.property = haylen::core::ContractValues::toC(value.property);
            result.type = static_cast<std::uint32_t>(value.type);
            result.interpolation = static_cast<std::uint32_t>(value.interpolation);
            result.times = value.times.data();
            result.timesCount = value.times.size();
            result.values = value.values.data();
            result.valuesCount = value.values.size();
            result.handles = value.handles.data();
            result.handlesCount = value.handles.size();
            result.strings = value.strings.data();
            result.stringsCount = value.strings.size();
            result.limits = value.limits;
            result.min = value.min;
            result.max = value.max;
            return result;
        }
        [[nodiscard]] static Track fromC(const HaylenAnimation3DClips3DTrack& value) noexcept {
            Track result;
            result.target = haylen::core::ContractValues::fromC(value.target);
            result.property = haylen::core::ContractValues::fromC(value.property);
            result.type = static_cast<Clips3DClient::KeyType>(value.type);
            result.interpolation = static_cast<haylen::animation::Interpolation>(value.interpolation);
            result.times = value.timesCount == 0 ? std::span<const float>() : std::span<const float>(value.times, value.timesCount);
            result.values = value.valuesCount == 0 ? std::span<const float>() : std::span<const float>(value.values, value.valuesCount);
            result.handles = value.handlesCount == 0 ? std::span<const float>() : std::span<const float>(value.handles, value.handlesCount);
            result.strings = value.stringsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.strings, value.stringsCount);
            result.limits = value.limits;
            result.min = value.min;
            result.max = value.max;
            result.next = value.header.next;
            return result;
        }
    };

    // A named moment of a clip, such as a footstep, which the event `event` of the component `animator3d` tells.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_CLIPS3D_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Clips3D.Event";

        float time{};
        std::string_view name{};
        haylen::core::Variant data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DClips3DEvent toC(const Event& value) {
            HaylenAnimation3DClips3DEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenAnimation3DClips3DEvent& value) {
            Event result;
            result.time = value.time;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // What a clip is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_CLIPS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Clips3D.Options";

        std::string_view name{};
        std::span<const HaylenAnimation3DClips3DTrack> tracks{};
        std::span<const HaylenAnimation3DClips3DEvent> events{};
        float duration{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DClips3DOptions toC(const Options& value) noexcept {
            HaylenAnimation3DClips3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.tracks = value.tracks.data();
            result.tracksCount = value.tracks.size();
            result.events = value.events.data();
            result.eventsCount = value.events.size();
            result.duration = value.duration;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation3DClips3DOptions& value) noexcept {
            Options result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.tracks = value.tracksCount == 0 ? std::span<const HaylenAnimation3DClips3DTrack>() : std::span<const HaylenAnimation3DClips3DTrack>(value.tracks, value.tracksCount);
            result.events = value.eventsCount == 0 ? std::span<const HaylenAnimation3DClips3DEvent>() : std::span<const HaylenAnimation3DClips3DEvent>(value.events, value.eventsCount);
            result.duration = value.duration;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.Clips3D";

    Clips3DClient() = default;
    explicit Clips3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DClips3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Clips3DClient::Options& options) const {
        const HaylenAnimation3DClips3DOptions optionsValue = Clips3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle clip) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, clip, &result, failure.getError());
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

    void release(HaylenHandle clip) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, clip, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimation3DClips3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d

namespace haylen::core {

template <> struct EnumNames<haylen::animation3d::Clips3DClient::KeyType> : EnumTable<haylen::animation3d::Clips3DClient::KeyType> {
    static constexpr std::array<Entry, 9> kNames{{{"number", Value::Number}, {"vec2", Value::Vec2}, {"vec3", Value::Vec3}, {"vec4", Value::Vec4}, {"quat", Value::Quat}, {"color", Value::Color}, {"weights", Value::Weights}, {"boolean", Value::Boolean}, {"string", Value::String}}};
};

} // namespace haylen::core
