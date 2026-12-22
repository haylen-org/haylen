#include "haylen/lua/Module.hpp"

namespace haylen::lua {

bool Module::isReplacement() const noexcept {
    return false;
}

void Module::stop(haylen::core::Engine&) {}

} // namespace haylen::lua
