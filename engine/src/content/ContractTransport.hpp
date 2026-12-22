#pragma once

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "haylen/content/Error.hpp"
#include "haylen/content/TransferClient.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::content {

// The transport of the content manager over the provider of `haylen.content.Transport`, the plugin `haylen.content.http` or the transport of a plugin of any language that the app chooses in its place.
class ContractTransport final : public Transport {
  public:
    ContractTransport(TransportClient provider, core::JobSystem& jobSystem) noexcept : client(provider), jobs(jobSystem) {}

    // A provider that refuses the request fails the download through `onComplete` on the next turn of the event loop, as every other failure of a download reaches the caller after `fetch` returned.
    std::shared_ptr<Transfer> fetch(Request request, Callbacks callbacks, core::Lifetime owner) override;

  private:
    // What the events of one download reach, shared by the callback of the provider and the transfer that the caller holds. A failure of the caller keeps its own reason, which the provider learns as a cancellation.
    struct Download {
        std::string url;
        Callbacks callbacks;
        core::Lifetime owner;
        TransferClient transfer;
        std::optional<Error> failure;
        bool completed = false;
    };

    // A download of the provider, which it releases once the caller lets it go.
    class ContractTransfer final : public Transfer {
      public:
        explicit ContractTransfer(std::shared_ptr<Download> state) noexcept : download(std::move(state)) {}
        ~ContractTransfer() override;

        ContractTransfer(const ContractTransfer&) = delete;
        ContractTransfer& operator=(const ContractTransfer&) = delete;

        void cancel() override;
        [[nodiscard]] bool isActive() const override;

      private:
        std::shared_ptr<Download> download;
    };

    [[nodiscard]] static TransportClient::Request ask(const Request& request);
    static void report(Download& download, const TransportClient::Event& event);
    static void receive(Download& download, const TransportClient::Event& event);
    static void complete(Download& download, std::optional<Error> failure);
    [[nodiscard]] static Error describe(const TransportClient::Event& event);

    TransportClient client;
    core::JobSystem& jobs;
};

} // namespace haylen::content
