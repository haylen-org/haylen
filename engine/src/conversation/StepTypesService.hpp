#pragma once

#include <map>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/conversation/StepTypesProvider.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::conversation {
class Extensions;
}

namespace haylen::conversation {

// The provider of `haylen.conversation.StepTypes`, which adds the kinds of steps of plugins and scripts to the extensions of conversations, until they are removed or their owners end.
class StepTypesService final : public StepTypesProvider {
  public:
    explicit StepTypesService(Extensions& target) noexcept : extensions(target) {}

    // Takes the owners of the kernel, which turn the owners of the contract into the owners of the kinds of steps, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    HaylenHandle add(std::string_view key, StepTypeClient type, HaylenOwner owner) override;
    void remove(HaylenHandle type) override;

  private:
    Extensions& extensions;
    std::optional<core::Owners> owners;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::conversation
