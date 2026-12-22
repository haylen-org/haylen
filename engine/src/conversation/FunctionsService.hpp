#pragma once

#include <map>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/conversation/FunctionsProvider.hpp"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::conversation {
class Extensions;
}

namespace haylen::conversation {

// The provider of `haylen.conversation.Functions`, which adds the functions of plugins and scripts to the extensions of conversations, until they are removed or their owners end.
class FunctionsService final : public FunctionsProvider {
  public:
    explicit FunctionsService(Extensions& target) noexcept : extensions(target) {}

    // Takes the owners of the kernel, which turn the owners of the contract into the owners of the functions, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, FunctionClient function, HaylenOwner owner) override;
    void remove(HaylenHandle function) override;

  private:
    Extensions& extensions;
    core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::conversation
