// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `0b172a7855ab0f5b684940a25788eae2f59b32711f603ef59dd5f64050e7f55e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.Timelines3D`, which calls the table of its provider. The timelines of cinema scenes that plugins make while the app runs, such as those of an editor of cutscenes or of a player of another format, and those of the files that the app loads. A timeline holds the clips that the animators of nodes show, the cuts between cameras, the sounds, the events and the keys of properties over the time of the scene, checked once, and any number of players share it. It lives until it is released or its owner ends, and for as long as a player or a script holds it.
class Timelines3DClient final {
  public:
    // What a timeline is made of.
    struct Options {
        std::string_view document{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DOptions toC(const Options& value) noexcept {
            HaylenAnimation3DTimelines3DOptions result{};
            result.header.type = HAYLEN_ANIMATION3D_TIMELINES3D_OPTIONS_TYPE;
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
        std::string_view name{};
        float duration{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DTimelines3DInfo toC(const Info& value) noexcept {
            HaylenAnimation3DTimelines3DInfo result{};
            result.header.type = HAYLEN_ANIMATION3D_TIMELINES3D_INFO_TYPE;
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
