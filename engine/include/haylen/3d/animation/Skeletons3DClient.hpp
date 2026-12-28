// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `0a935c91007f6ca3f0dfd050e853b85ea3320e0365c9015739ce6142df3bbb78`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.Skeletons3D`, which calls the table of its provider. The 3D skeletons that plugins make while the app runs, such as the character of an editor or of a motion capture, and those of the models that the app loads. A skeleton holds the bones that many characters share, and it stays as it was made. It lives until it is released or its owner ends, and for as long as an animator, a model or a script holds it.
class Skeletons3DClient final {
  public:
    // What a skeleton is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_SKELETONS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Skeletons3D.Options";

        std::span<const HaylenAnimation3DSkeleton3DBone> bones{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DSkeletons3DOptions toC(const Options& value) noexcept {
            HaylenAnimation3DSkeletons3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bones = value.bones.data();
            result.bonesCount = value.bones.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation3DSkeletons3DOptions& value) noexcept {
            Options result;
            result.bones = value.bonesCount == 0 ? std::span<const HaylenAnimation3DSkeleton3DBone>() : std::span<const HaylenAnimation3DSkeleton3DBone>(value.bones, value.bonesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.Skeletons3D";

    Skeletons3DClient() = default;
    explicit Skeletons3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DSkeletons3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Skeletons3DClient::Options& options) const {
        const HaylenAnimation3DSkeletons3DOptions optionsValue = Skeletons3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle skeleton) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, skeleton, &result, failure.getError());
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

    void release(HaylenHandle skeleton) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, skeleton, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimation3DSkeletons3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d
