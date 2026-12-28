#include "platform/ContractClipboard.hpp"

#include <utility>
#include <vector>

#include "haylen/platform/ClipboardClient.hpp"
#include "haylen/platform/ContractAnswers.hpp"

namespace haylen::platform {

HaylenCallback ContractClipboard::make(std::function<void(SystemAnswer answer, std::string text)> function) {
    // clang-format off
    return core::ContractCallback::make<ClipboardClient::Contents>([function = std::move(function)](const ClipboardClient::Contents& value) {
        function(ContractAnswers::read(value.answer), std::string(value.text));
    });
    // clang-format on
}

void ContractClipboard::send(const core::ContractCallback& callback, const SystemAnswer& answer, std::string_view text) {
    std::vector<HaylenPlatformAnswerRequirement> missing;
    const HaylenPlatformClipboardContents contents = ClipboardClient::Contents::toC({.answer = ContractAnswers::write(answer, missing), .text = text});
    callback.invoke(contents.header);
}

} // namespace haylen::platform
