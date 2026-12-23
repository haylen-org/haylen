#pragma once

#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/text/RichText.hpp"

namespace haylen::lua {

template <> struct Type<haylen::text::RichText> {
    static constexpr const char* kName = "haylen.RichText";
    using Storage = std::shared_ptr<haylen::text::RichText>;
};

} // namespace haylen::lua
