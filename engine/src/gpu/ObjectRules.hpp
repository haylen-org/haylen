#pragma once

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

// The objects that the calls of a device name, which exist from their make to their destroy, so a call that names one after its destroy or a handle that no make returned breaks the contract.
class ObjectRules final {
  public:
    // Throws `ContractError` of the rule `MissingObject` for an object that does not exist.
    template <typename Object> [[nodiscard]] static Object& require(Object* object) {
        if (object == nullptr) {
            throw ContractError(ContractError::Rule::MissingObject);
        }

        return *object;
    }

    // Throws `ContractError` of the rule `Bindings` for an object that the bindings of a draw name and that does not exist.
    template <typename Object> [[nodiscard]] static Object& requireBound(Object* object) {
        if (object == nullptr) {
            throw ContractError(ContractError::Rule::Bindings);
        }

        return *object;
    }

    // Throws `ContractError` of the rule `KeptHandle` for a handle that a live object already has or that names nothing.
    static void requireKept(bool free) {
        if (!free) {
            throw ContractError(ContractError::Rule::KeptHandle);
        }
    }
};

} // namespace haylen::gpu
