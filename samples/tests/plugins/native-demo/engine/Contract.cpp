#include "Contract.hpp"

namespace native_demo_plugin {

HaylenResult Contract::fail(HaylenError* error, HaylenResult result, std::string_view message) noexcept {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return result;
}

} // namespace native_demo_plugin
