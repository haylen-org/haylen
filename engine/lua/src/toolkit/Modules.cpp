#include "haylen/lua/Modules.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>

namespace haylen::lua {

void Modules::clear() noexcept {
    while (!entries.empty()) {
        entries.pop_back();
    }
}

void Modules::checkName(std::string_view name, bool replacement) const {
    std::size_t taken = 0;
    for (const Entry& entry : entries) {
        if (entry.module->getName() != name) {
            continue;
        }

        if (!replacement) {
            throw std::invalid_argument("The Lua module \"" + std::string(name) + "\" is already added. Give each module a name of its own, or make the module a replacement of that one.");
        }

        if (entry.module->isReplacement()) {
            throw std::invalid_argument("Another module replaces the Lua module \"" + std::string(name) + "\" already.");
        }

        ++taken;
    }

    if (replacement && taken == 0) {
        throw std::invalid_argument("The Lua module \"" + std::string(name) + "\" replaces no module of the engine, since none has its name. Make it a module of its own.");
    }
}

// A missing module has no instance that could name it, and the names of C++ types differ by compiler, so the message names neither.
void Modules::throwMissing() {
    throw std::logic_error("Code of the app asks for a Lua module that the Lua state does not hold. Add the module to the script plugin before code asks for it.");
}

} // namespace haylen::lua
