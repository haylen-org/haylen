#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/content/Error.hpp"
#include "haylen/content/TransferClient.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::content {

// The transport of the content manager over the provider of `haylen.content.Transport`, the plugin `haylen.content.http` or the transport of a plugin of any language that the app chooses in its place. It holds every download until the download completes or its owner ends, whether or not the caller keeps the transfer.
class ContractTransport final : public Transport {
  public:
    ContractTransport(TransportClient provider, core::JobSystem& jobSystem) noexcept : client(provider), jobs(jobSystem) {}
    ~ContractTransport() override;

    ContractTransport(const ContractTransport&) = delete;
    ContractTransport& operator=(const ContractTransport&) = delete;

    // A provider that refuses the request fails the download through `onComplete` on the next turn of the event loop, as every other failure of a download reaches the caller after `fetch` returned.
    std::shared_ptr<Transfer> fetch(Request request, Callbacks callbacks, core::Lifetime owner) override;

    // Ends the downloads that ran past the time that their bytes take, once per frame. A download whose server sends the whole file keeps the time of the whole file, which its provider watches.
    void update();

  private:
    // What the events of one download reach, shared by the callback of the provider, the transport and the transfer that the caller holds. A failure of the caller keeps its own reason, which the provider learns as a cancellation.
    struct Download {
        std::string url;
        Callbacks callbacks;
        core::Lifetime owner;
        std::chrono::steady_clock::time_point deadline;
        TransferClient transfer;
        std::optional<Error> failure;
        bool whole = false;
        bool completed = false;

        // Ends the download with its owner.
        core::Connection ending;
    };

    class ContractTransfer final : public Transfer {
      public:
        explicit ContractTransfer(std::shared_ptr<Download> state) noexcept : download(std::move(state)) {}

        void cancel() override;
        [[nodiscard]] bool isActive() const override;

      private:
        std::shared_ptr<Download> download;
    };

    [[nodiscard]] static TransportClient::Request ask(const Request& request);
    void report(const std::shared_ptr<Download>& download, const TransportClient::Event& event);
    static void receive(Download& download, const TransportClient::Event& event);
    void complete(const std::shared_ptr<Download>& download, std::optional<Error> failure);
    void abandon(const std::shared_ptr<Download>& download);

    // Releases the transfer on the next turn of the event loop, since an event of the provider may still run on it.
    void releaseLater(const std::shared_ptr<Download>& download);
    static void release(Download& download) noexcept;
    [[nodiscard]] static Error describe(const TransportClient::Event& event);

    TransportClient client;
    core::JobSystem& jobs;
    std::vector<std::shared_ptr<Download>> downloads;
    core::LifetimeSource lifetime;
};

} // namespace haylen::content
