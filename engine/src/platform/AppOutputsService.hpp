#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/platform/AppOutputsProvider.hpp"
#include "haylen/platform/Output.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

// The provider of `haylen.platform.AppOutputs`, which the platform plugin owns: it opens the outputs of plugins of any language among the outputs of the app, the same ones that C++ and scripts open.
class AppOutputsService final : public AppOutputsProvider {
  public:
    // Takes the engine, whose outputs it opens and whose kernel turns the owners of the contract into lifetimes, and the service that hands out the targets.
    void start(core::Engine& owner, graphics::RenderTargetsClient renderTargets) noexcept;

    [[nodiscard]] std::uint32_t open(std::string_view display, const OutputsClient::Options& options, HaylenOwner owner) override;
    void listOutputs(HaylenSink sink) noexcept override;
    [[nodiscard]] AppOutputsClient::Description describe(std::uint32_t output) override;
    [[nodiscard]] HaylenHandle getTarget(std::uint32_t output, HaylenOwner owner) override;
    void close(std::uint32_t output) override;

  private:
    [[nodiscard]] static AppOutputsClient::Description toDescription(const Output& output) noexcept;
    [[nodiscard]] std::shared_ptr<Output> get(std::uint32_t output) const;

    core::Engine* engine = nullptr;
    graphics::RenderTargetsClient targets;
};

} // namespace haylen::platform
