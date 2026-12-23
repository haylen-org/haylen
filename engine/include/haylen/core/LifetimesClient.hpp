// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `97cc626137e8f934a91208a6c6c41d4befb2f22537218de5861328ed2bd93f71`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Lifetimes`, which calls the table of its provider. The owners of what plugins register, each one a lifetime of the kernel. When an owner ends, every registration, listener, sink, task and hold made under it ends and its callbacks are released once, on the frame thread. An owner of 0 belongs to nothing and never ends.
class LifetimesClient final {
  public:
    // How an owner is made.
    struct Options {
        HaylenOwner parent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreLifetimesOptions toC(const Options& value) noexcept {
            HaylenCoreLifetimesOptions result{};
            result.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
            result.header.next = value.next;
            result.parent = value.parent;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreLifetimesOptions& value) noexcept {
            Options result;
            result.parent = value.parent;
            result.next = value.header.next;
            return result;
        }
    };

    // An owner that ended, which a callback of `addEndAction` receives.
    struct Ended {
        HaylenOwner target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreLifetimesEnded toC(const Ended& value) noexcept {
            HaylenCoreLifetimesEnded result{};
            result.header.type = HAYLEN_CORE_LIFETIMES_ENDED_TYPE;
            result.header.next = value.next;
            result.target = value.target;
            return result;
        }
        [[nodiscard]] static Ended fromC(const HaylenCoreLifetimesEnded& value) noexcept {
            Ended result;
            result.target = value.target;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Lifetimes";

    LifetimesClient() = default;
    explicit LifetimesClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreLifetimesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenOwner create(const LifetimesClient::Options& options) const {
        const HaylenCoreLifetimesOptions optionsValue = LifetimesClient::Options::toC(options);
        HaylenOwner result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void end(HaylenOwner target) const noexcept {
        table->end(self, target);
    }

    void retire(HaylenOwner target) const noexcept {
        table->retire(self, target);
    }

    void cancelRetirement(HaylenOwner target) const noexcept {
        table->cancelRetirement(self, target);
    }

    [[nodiscard]] bool isEnded(HaylenOwner target) const noexcept {
        return table->isEnded(self, target);
    }

    [[nodiscard]] bool isRetiring(HaylenOwner target) const noexcept {
        return table->isRetiring(self, target);
    }

    [[nodiscard]] HaylenHandle addEndAction(HaylenOwner target, HaylenCallback callback) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->addEndAction(self, target, callback, &result, failure.getError());
        failure.check(code, kName, "addEndAction");
        return result;
    }

    void removeEndAction(HaylenHandle action) const noexcept {
        table->removeEndAction(self, action);
    }

  private:
    const HaylenCoreLifetimesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
