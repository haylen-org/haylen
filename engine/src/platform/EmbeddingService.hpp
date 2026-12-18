#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingProvider.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::platform {

// Provides `haylen.core.Embedding` for the player of the process, which every runtime of a port drives through the contract, and hands the reports of the player to the listeners of the embedder, such as the page of the web runtime and the frame pacer of Apple platforms. It runs on the frame thread.
class EmbeddingService final : public core::EmbeddingProvider {
  public:
    [[nodiscard]] bool launch(core::EmbeddingClient::Phase phase) noexcept override;
    void create(const core::EmbeddingClient::Options& options) override;
    void start() override;
    void frame(double seconds) noexcept override;
    void suspend() noexcept override;
    void resume() noexcept override;
    void destroy() noexcept override;
    void shutdown() noexcept override;
    void listen(HaylenCallback listener, const core::EmbeddingClient::ListenOptions& options) override;
    [[nodiscard]] std::int32_t getExitStatus() noexcept override;

    // Hands every listener whose owner lasts the report, with the error record of a failed start as JSON.
    void report(core::EmbeddingClient::ReportKind kind, std::string_view failure = {}) noexcept;

  private:
    struct Listener {
        std::shared_ptr<core::ContractCallback> callback;
        core::Lifetime owner;
    };

    std::vector<Listener> listeners;

    // How many reports are being delivered, inside one another.
    int delivering = 0;
};

} // namespace haylen::platform
