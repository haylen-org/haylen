// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `c6392b8d6a0ca116b0c20fc3ecfb1ca7f6504d35c4a3b2d7eaa4796ce31a0597`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.BehaviorOperations3D`, which calls the table of its provider. The operations that the nodes of the behavior graphs of models run for the glTF extensions that plugins implement, beside those of `KHR_interactivity`, `KHR_node_selectability` and `KHR_node_hoverability` that the engine runs itself.
class BehaviorOperations3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.BehaviorOperations3D";

    BehaviorOperations3DClient() = default;
    explicit BehaviorOperations3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DBehaviorOperations3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view extension, std::string_view name, BehaviorOperation3DClient operation, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(extension), haylen::core::ContractValues::toC(name), operation.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle operation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, operation, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphics3DBehaviorOperations3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
