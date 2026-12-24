// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `e576f08045dd5680ed32e75f1a2bcbcf21ac7b5139ce69b1f2e845a44d8235b5`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/Antialiasing3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Antialiasings3D`, which calls the table of its provider. The antialiasing methods of plugins, which the 3D views whose cameras name them run in place of the built-in ones, until they are removed or their owners end.
class Antialiasings3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.Antialiasings3D";

    Antialiasings3DClient() = default;
    explicit Antialiasings3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DAntialiasings3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, Antialiasing3DClient method, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), method.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle method) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, method, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphics3DAntialiasings3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
