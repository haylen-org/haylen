#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/SystemAnswer.hpp"

namespace haylen::platform {

// Carries what a read of the clipboard found across the plugin contract, as the struct `Contents` of `haylen.platform.Clipboard`.
class ContractClipboard final {
  public:
    // Makes the callback of the contract that hands the answer and the text of each read to the function.
    [[nodiscard]] static HaylenCallback make(std::function<void(SystemAnswer answer, std::string text)> function);

    // Hands the answer and the text of a read to a callback of the contract.
    static void send(const core::ContractCallback& callback, const SystemAnswer& answer, std::string_view text);
};

} // namespace haylen::platform
