#pragma once

#include <functional>
#include <memory>
#include <string>

#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindDescriptor.hpp"

namespace haylen::ui {

// A kind of nodes as `ComponentRegistry` holds it, a built-in one or one that a plugin or a script added while the app runs.
struct RegisteredKind {
    // What every node of a kind shares, such as the functions of a kind of Lua, which a kind that a hot reload adds in the place of this one changes under the nodes that show.
    class Shared {
      public:
        virtual ~Shared() = default;

        // Takes the definition of what the nodes of the added kind share, or returns `false` for one that the nodes of this kind cannot take.
        virtual bool takeOver(Shared& added) = 0;
    };

    std::string name;
    std::shared_ptr<KindDescriptor> descriptor;
    std::function<std::unique_ptr<Component>()> create;
    std::shared_ptr<Shared> shared{};
    bool builtIn = false;

    // Whether the kind builds the nodes of the built-in kind of its name while it lives.
    bool replaces = false;

    // The name that no other kind that lasts until its owner ends has, the full one for a kind of the engine and for one that replaces it, so a kind of an app never waits for them.
    [[nodiscard]] const std::string& getName() const noexcept {
        return descriptor->isBuiltIn() ? descriptor->getFullName() : name;
    }
};

} // namespace haylen::ui
