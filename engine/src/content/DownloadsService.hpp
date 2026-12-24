#pragma once

#include <span>
#include <string_view>

#include "core/PendingCallbacks.hpp"
#include "haylen/content/DownloadsProvider.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::content {

class ContentManager;

// The provider of `haylen.content.Downloads`, through which plugins of every language bring the content of the app and its updates.
class DownloadsService final : public DownloadsProvider {
  public:
    void start(ContentManager& content, const core::LifetimesService& owners) noexcept;
    void stop();

    [[nodiscard]] DownloadsClient::State getState() override;
    [[nodiscard]] bool isLocal(std::string_view path) override;
    [[nodiscard]] bool isGroupLocal(std::string_view group) override;
    void prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) override;
    void check(HaylenOwner owner, HaylenCallback checked) override;
    void download(HaylenOwner owner, HaylenCallback finished) override;
    void apply() override;
    void cancel() noexcept override;

  private:
    // Answers the callback of a call without a value.
    void finish(HaylenHandle pending, const core::Result<void, Error>& result);

    // Runs a call of the manager and answers `unsupported` where the app has no updates and `invalid` for an asset that does not exist.
    template <typename Call> static decltype(auto) answer(const Call& call);

    ContentManager* manager = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    core::PendingCallbacks callbacks;
    core::LifetimeSource alive;

    // The failure of the last state, whose texts stay valid until the next call.
    core::Failure stated;
};

} // namespace haylen::content
