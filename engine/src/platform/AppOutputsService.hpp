#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/platform/AppOutputsProvider.hpp"
#include "haylen/platform/Output.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

// The provider of `haylen.platform.AppOutputs`, which the platform plugin owns: it opens the outputs of plugins of any language among the outputs of the app, the same ones that C++ and scripts open, and closes each one with its owner.
class AppOutputsService final : public AppOutputsProvider {
  public:
    // Takes the engine, whose outputs it opens and whose kernel turns the owners of the contract into lifetimes, and the service that hands out the targets.
    void start(core::Engine& owner, graphics::RenderTargetsClient renderTargets) noexcept;

    // Lets go of the owners. The outputs close with the engine.
    void stop() noexcept;

    [[nodiscard]] std::uint32_t open(std::string_view display, const OutputsClient::Options& options, HaylenOwner owner) override;
    void listOutputs(HaylenSink sink) noexcept override;
    [[nodiscard]] AppOutputsClient::Description describe(std::uint32_t output) override;
    [[nodiscard]] HaylenHandle getTarget(std::uint32_t output, HaylenOwner owner) override;
    void close(std::uint32_t output) override;

  private:
    // An output with the end of the owner that closes it.
    struct Owned {
        std::shared_ptr<Output> output;
        core::ScopedConnection ending;
    };

    [[nodiscard]] static AppOutputsClient::Description toDescription(const Output& output) noexcept;
    [[nodiscard]] std::shared_ptr<Output> get(std::uint32_t output) const;

    core::Engine* engine = nullptr;
    graphics::RenderTargetsClient targets;
    std::vector<Owned> owned;
};

} // namespace haylen::platform
