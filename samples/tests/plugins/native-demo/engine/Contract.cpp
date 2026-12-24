#include "Contract.hpp"

#include <stdexcept>

namespace native_demo_plugin {

HaylenResult Contract::fail(HaylenError* error, HaylenResult result, std::string_view message) noexcept {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return result;
}

HaylenError Contract::into(std::string& message) noexcept {
    return {.user = &message, .write = &Contract::keep};
}

void Contract::require(HaylenResult result, const std::string& message) {
    if (result != HAYLEN_RESULT_OK) {
        throw std::runtime_error(message);
    }
}

void Contract::keep(void* user, HaylenString message, HaylenString) {
    static_cast<std::string*>(user)->assign(view(message));
}

} // namespace native_demo_plugin
