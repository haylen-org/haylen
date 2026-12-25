#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/platform/HostAppProvider.hpp"

namespace haylen::platform {

class EmbeddedHostPlugin;

// The provider of `haylen.platform.HostApp`, through which plugins of an embedded app exchange messages with the app around it.
class HostAppService final : public HostAppProvider {
  public:
    explicit HostAppService(EmbeddedHostPlugin& owner);

    void start(const core::Owners& value) noexcept;
    void stop();

    void send(std::string_view name, std::string_view data) override;
    HaylenHandle listen(HaylenCallback listener, HaylenOwner owner) override;
    void removeListener(HaylenHandle listener) override;

  private:
    struct Listener {
        core::ContractCallback callback;
        core::Connection connection;
    };

    EmbeddedHostPlugin& host;
    std::optional<core::Owners> owners;
    core::OwnedEntries<std::shared_ptr<Listener>> listeners;
};

} // namespace haylen::platform
