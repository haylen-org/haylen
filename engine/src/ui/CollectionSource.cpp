#include "haylen/ui/CollectionSource.hpp"

#include <string>
#include <string_view>

namespace haylen::ui {

void CollectionSource::storeValue(core::Json& value, const core::Json& from) {
    if (from.is_string()) {
        storeText(value, from.get_ref<const std::string&>());
        return;
    }

    value = from;
}

void CollectionSource::storeText(core::Json& value, std::string_view text) {
    if (value.is_string()) {
        value.get_ref<std::string&>().assign(text);
        return;
    }

    value = std::string(text);
}

} // namespace haylen::ui
