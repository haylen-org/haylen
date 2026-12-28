// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `dd4a297118a6aa8cfc4f5ae15677b9f347b72942b5402035a705e68bc4223c9b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation2d {

// The client of the service `haylen.animation2d.Skeletons2D`, which calls the table of its provider. The 2D skeletons that plugins make while the app runs, such as the character of an editor or of a server, and those of the files that the app loads. A skeleton holds the bones, the slots, the skins, the constraints and the clips that many characters share, and it stays as it was made. It lives until it is released or its owner ends, and for as long as an animator or a script holds it.
class Skeletons2DClient final {
  public:
    // What a skeleton is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SKELETONS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.Skeletons2D.Options";

        std::string_view document{};
        HaylenHandle atlas{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSkeletons2DOptions toC(const Options& value) noexcept {
            HaylenAnimation2DSkeletons2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.document = haylen::core::ContractValues::toC(value.document);
            result.atlas = value.atlas;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimation2DSkeletons2DOptions& value) noexcept {
            Options result;
            result.document = haylen::core::ContractValues::fromC(value.document);
            result.atlas = value.atlas;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation2d.Skeletons2D";

    Skeletons2DClient() = default;
    explicit Skeletons2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DSkeletons2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Skeletons2DClient::Options& options) const {
        const HaylenAnimation2DSkeletons2DOptions optionsValue = Skeletons2DClient::Options::toC(options);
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
    const HaylenAnimation2DSkeletons2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d
