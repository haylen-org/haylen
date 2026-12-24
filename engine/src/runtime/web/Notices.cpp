#include "runtime/web/Notices.hpp"

#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Failure.hpp"

namespace haylen::platform::web {

Notices::Notices(std::shared_ptr<Page> owningPage) : page(std::move(owningPage)) {}

void Notices::read(std::string_view file, HaylenCallback contents) {
    // clang-format off
    page->readNotice(file, [held = std::make_shared<core::ContractCallback>(contents)](const SystemAnswer& answer, const std::string& text) {
        const std::string_view code = answer.message.empty() ? std::string_view() : core::Failure::kFailed;
        held->invoke(NoticesClient::Contents::toC({.text = text, .code = code, .message = answer.message}).header);
    });
    // clang-format on
}

} // namespace haylen::platform::web
