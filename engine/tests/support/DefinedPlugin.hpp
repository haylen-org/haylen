#pragma once

#include <functional>
#include <utility>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::test {

// A plugin of C++ whose definition the test writes, for the tests of the plugin set that need no behavior of their own.
class DefinedPlugin final : public core::Plugin {
  public:
    explicit DefinedPlugin(std::function<void(core::PluginDefinition&)> writer) : write(std::move(writer)) {}

    void define(core::PluginDefinition& definition) override {
        write(definition);
    }

  private:
    std::function<void(core::PluginDefinition&)> write;
};

} // namespace haylen::test
