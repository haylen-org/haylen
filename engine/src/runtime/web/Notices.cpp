#include "runtime/web/Notices.hpp"

#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"

namespace haylen::platform::web {

Notices::Notices(std::shared_ptr<Page> owningPage) : page(std::move(owningPage)) {}

void Notices::read(std::string_view file, HaylenCallback contents) {
    // clang-format off
    page->readNotice(file, [held = std::make_shared<core::ContractCallback>(contents)](const SystemAnswer& answer, const std::string& text) {
        held->invoke(NoticesClient::Contents::toC({.text = text, .message = answer.message}).header);
    });
    // clang-format on
}

} // namespace haylen::platform::web
