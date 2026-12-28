// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `cff14f5a791538f80572e14a73e652e3d409e9f7f108d4586062f224fde612b9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ApplicationClient.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Applications`, which calls the table of its provider. The kinds of apps that the language runtimes of the process run, such as an app of C# or of a small language of a plugin, which the kernel keeps. The `kind` of `haylen.json` names the kind of an app, and the player makes the application of an app whose kind a runtime added here, while the kinds `lua` and `cpp` are the applications that the program of the process makes itself.
class ApplicationsClient final {
  public:
    // What a kind of apps is.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Applications.Description";

        std::string_view kind{};
        std::string_view entry{};
        std::string_view code{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreApplicationsDescription toC(const Description& value) noexcept {
            HaylenCoreApplicationsDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = core::ContractValues::toC(value.kind);
            result.entry = core::ContractValues::toC(value.entry);
            result.code = core::ContractValues::toC(value.code);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenCoreApplicationsDescription& value) noexcept {
            Description result;
            result.kind = core::ContractValues::fromC(value.kind);
            result.entry = core::ContractValues::fromC(value.entry);
            result.code = core::ContractValues::fromC(value.code);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Applications";

    ApplicationsClient() = default;
    explicit ApplicationsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreApplicationsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(const ApplicationsClient::Description& description, ApplicationClient application, HaylenOwner owner) const {
        const HaylenCoreApplicationsDescription descriptionValue = ApplicationsClient::Description::toC(description);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &descriptionValue, application.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle application) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, application, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenCoreApplicationsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
