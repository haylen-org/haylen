#pragma once

#include <string>
#include <utility>

#include "haylen/core/Application.hpp"
#include "haylen/core/ApplicationClient.hpp"

namespace haylen::core {

// The application of an app whose kind a language runtime added through `haylen.core.Applications`, which hands the object of the runtime the entry of the app as the engine of the app starts, and tells it when the engine stops.
class ContractApplication final : public Application {
  public:
    ContractApplication(ApplicationClient value, std::string path) noexcept : runtime(value), entry(std::move(path)) {}

    void start(Engine& engine) override;
    void stop(Engine& engine) override;

  private:
    ApplicationClient runtime;
    std::string entry;
};

} // namespace haylen::core
