#pragma once

#include <functional>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "support/DefinedPlugin.hpp"

namespace haylen::test {

// Gives the process of a fixture a service that the test implements, as the runtime of a platform or a plugin of the process provides one.
class ProcessServices final {
  public:
    // Returns the plugins of the process for `EngineFixture::Options`, whose one plugin provides the object, which the test keeps while the fixture lives.
    [[nodiscard]] static std::function<void(core::PluginSet&)> provide(std::string_view service, HaylenObject object) {
        // clang-format off
        return [service, object](core::PluginSet& set) {
            set.add(std::make_unique<DefinedPlugin>([service, object](core::PluginDefinition& definition) {
                definition.setId("test.service");
                definition.setScope(core::PluginDefinition::Scope::Process);
                definition.provide(service, object);
            }));
        };
        // clang-format on
    }
};

} // namespace haylen::test
