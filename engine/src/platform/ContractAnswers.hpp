#pragma once

#include <functional>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/SystemAnswer.hpp"

namespace haylen::platform {

// Carries the answers of the calls that the system may refuse across the plugin contract, as the struct `Answer` of the platform context.
class ContractAnswers final {
  public:
    // Makes the callback of the contract that hands each answer to the function.
    [[nodiscard]] static HaylenCallback make(std::function<void(SystemAnswer answer)> function);

    // Hands the answer to a callback of the contract.
    static void send(const core::ContractCallback& callback, const SystemAnswer& value);

    // Holds a callback of the contract in a function that hands it each answer, which a provider passes to the code of its platform.
    [[nodiscard]] static std::function<void(SystemAnswer answer)> hold(HaylenCallback callback);

    // Describes an answer for the contract, whose requirements borrow the entries that the caller keeps.
    [[nodiscard]] static Answer write(const SystemAnswer& value, std::vector<HaylenPlatformAnswerRequirement>& missing);

    // Copies an answer that the contract borrows only while its callback runs.
    [[nodiscard]] static SystemAnswer read(const Answer& value);
};

} // namespace haylen::platform
