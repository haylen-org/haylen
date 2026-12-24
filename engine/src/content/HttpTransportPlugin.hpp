#pragma once

#include <memory>
#include <optional>

#include "content/HttpTransport.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/TransferClient.hpp"
#include "haylen/content/TransferProvider.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/content/TransportProvider.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::content {

// Provides `haylen.content.Transport` over HTTP and HTTPS, which the content manager downloads through unless the app removes this plugin or chooses another provider of the service.
class HttpTransportPlugin final : public core::Plugin, public TransportProvider {
  public:
    void define(core::PluginDefinition& definition) override;

    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] TransferClient fetch(const TransportClient::Request& request, HaylenCallback events) override;

  private:
    // One download over HTTP, which reports to the callback of the caller until the caller releases it.
    class HttpTransfer final : public TransferProvider {
      public:
        HttpTransfer(HttpTransport& transport, const TransportClient::Request& request, HaylenCallback events);

        void cancel() noexcept override;
        [[nodiscard]] bool isActive() noexcept override;
        void release() noexcept override;

      private:
        [[nodiscard]] static Transport::Request toRequest(const TransportClient::Request& request);
        [[nodiscard]] static TransportClient::FailureReason toReason(Error::Code code) noexcept;

        void report(const TransportClient::Event& event) const;

        core::ContractCallback listener;
        core::LifetimeSource lifetime;
        std::shared_ptr<Transport::Transfer> transfer;
    };

    HaylenObject chainObject{};
    std::optional<HttpTransport> http;
};

} // namespace haylen::content
