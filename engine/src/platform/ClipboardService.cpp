#include "platform/ClipboardService.hpp"

#include <memory>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "platform/ContractClipboard.hpp"

namespace haylen::platform {

ClipboardService::ClipboardService(Functions value) : functions(std::move(value)) {}

void ClipboardService::setText(std::string_view text, HaylenCallback answer) {
    const auto held = std::make_shared<core::ContractCallback>(answer);
    functions.write(text, [held](SystemAnswer reply) { ContractAnswers::send(*held, reply); });
}

// The text stays valid until the next call, as the contract describes.
std::string_view ClipboardService::getText() noexcept {
    lastText = functions.text();
    return lastText;
}

void ClipboardService::readText(HaylenCallback contents) {
    const auto held = std::make_shared<core::ContractCallback>(contents);
    functions.read([held](SystemAnswer answer, std::string value) { ContractClipboard::send(*held, answer, value); });
}

} // namespace haylen::platform
