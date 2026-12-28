// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `1de5d0e9aa7268ca11e0c361c0c6a78e4cd480c9b27a3697d9a2073933e3d267`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/ModifierPose3DClient.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::animation3d {

// The client of the interface `haylen.animation3d.SkeletonModifier3D`, which calls the table of its provider. A kind of skeleton modifier of a plugin, which makes one modifier for each animator that an app adds it to. Every function runs on the frame thread, and a function that fails reaches the app as an error, while the pose of the character stays as its clips wrote it.
class SkeletonModifier3DClient final {
  public:
    // What an app asks of a new modifier.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_SKELETON_MODIFIER3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.SkeletonModifier3D.Options";

        haylen::core::Variant description{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DSkeletonModifier3DOptions toC(const Options& value) {
            HaylenAnimation3DSkeletonModifier3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.description = haylen::core::ContractValues::toC(value.description);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation3DSkeletonModifier3DOptions& value) {
            Options result;
            result.description = haylen::core::ContractValues::fromC(value.description);
            result.next = value.header.next;
            return result;
        }
    };

    // A run of the values that a modifier keeps between updates.
    struct Values {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_SKELETON_MODIFIER3D_VALUES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.SkeletonModifier3D.Values";

        std::span<const float> values{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DSkeletonModifier3DValues toC(const Values& value) noexcept {
            HaylenAnimation3DSkeletonModifier3DValues result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.values = value.values.data();
            result.valuesCount = value.values.size();
            return result;
        }
        [[nodiscard]] static Values fromC(const HaylenAnimation3DSkeletonModifier3DValues& value) noexcept {
            Values result;
            result.values = value.valuesCount == 0 ? std::span<const float>() : std::span<const float>(value.values, value.valuesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.SkeletonModifier3D";

    SkeletonModifier3DClient() = default;
    explicit SkeletonModifier3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DSkeletonModifier3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->create == nullptr) {
            return "the function \"create\"";
        }
        if (table->apply == nullptr) {
            return "the function \"apply\"";
        }
        if ((table->save == nullptr) != (table->restore == nullptr)) {
            return "all of the functions \"save\" and \"restore\" or none of them";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t create(const SkeletonModifier3DClient::Options& options) const {
        const HaylenAnimation3DSkeletonModifier3DOptions optionsValue = SkeletonModifier3DClient::Options::toC(options);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void bind(std::uint64_t modifier, Skeleton3DClient skeleton) const {
        if (table->bind == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->bind(self, modifier, skeleton.getObject(), failure.getError());
        failure.check(code, kName, "bind");
    }

    void apply(std::uint64_t modifier, ModifierPose3DClient pose) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, modifier, pose.getObject(), failure.getError());
        failure.check(code, kName, "apply");
    }

    [[nodiscard]] bool isMoving(std::uint64_t modifier) const noexcept {
        if (table->isMoving == nullptr) {
            return false;
        }
        return table->isMoving(self, modifier);
    }

    void reset(std::uint64_t modifier) const {
        if (table->reset == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reset(self, modifier, failure.getError());
        failure.check(code, kName, "reset");
    }

    void save(std::uint64_t modifier, HaylenSink values) const {
        if (table->save == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, modifier, values, failure.getError());
        failure.check(code, kName, "save");
    }

    void restore(std::uint64_t modifier, std::span<const float> values) const {
        if (table->restore == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, modifier, values.data(), values.size(), failure.getError());
        failure.check(code, kName, "restore");
    }

    void shiftOrigin(std::uint64_t modifier, haylen::math::DVec3 offset) const {
        if (table->shiftOrigin == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shiftOrigin(self, modifier, haylen::core::ContractValues::toC(offset), failure.getError());
        failure.check(code, kName, "shiftOrigin");
    }

    void destroy(std::uint64_t modifier) const noexcept {
        if (table->destroy == nullptr) {
            return;
        }
        table->destroy(self, modifier);
    }

  private:
    const HaylenAnimation3DSkeletonModifier3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d
