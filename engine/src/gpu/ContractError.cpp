#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

ContractError::ContractError(Rule broken) : std::logic_error("Haylen hit an internal error in its graphics device. Report it with the steps that led to it."), rule(broken) {}

ContractError::ContractError(Rule broken, Hazard raced, std::string_view passLabel, std::string_view resourceLabel) : ContractError(broken) {
    hazard = raced;
    pass.assign(passLabel);
    resource.assign(resourceLabel);
}

} // namespace haylen::gpu
