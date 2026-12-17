#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesProvider.hpp"

namespace haylen::core {

// The provider of `haylen.core.Lifetimes`, which keeps the owners of the process, each one a `LifetimeSource` of its own. The services of the kernel and of each engine turn an owner into the `Lifetime` of their C++ registrations and release the callbacks of the contract that they keep for it once it ends. A callback of `onEnd` runs inside the end of its owner, where no caller hears its failure, so the failure goes to the reporter, which hands it to the frame thread.
class LifetimesService final : public LifetimesProvider {
  public:
    using Reporter = std::function<void(std::exception_ptr failure)>;

    explicit LifetimesService(Reporter failures) noexcept : report(std::move(failures)) {}

    [[nodiscard]] HaylenOwner create(const LifetimesClient::Options& options) override;
    void end(HaylenOwner target) noexcept override;
    [[nodiscard]] bool isEnded(HaylenOwner target) noexcept override;
    void onEnd(HaylenOwner target, HaylenCallback callback) override;

    // Returns the lifetime of an owner, which never ends for 0. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended or that the kernel never made.
    [[nodiscard]] Lifetime toLifetime(HaylenOwner owner) const;

    // Runs the action once the owner ends, such as the release of a callback that a registration keeps. Nothing runs for the owner 0, which never ends. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended or that the kernel never made.
    void onEnd(HaylenOwner owner, std::function<void()> action);

    // Releases the callback once the owner ends, unless its holder let it go before.
    void releaseOnEnd(HaylenOwner owner, const std::shared_ptr<ContractCallback>& callback);

  private:
    struct Slot {
        std::uint32_t generation = 0;
        std::unique_ptr<LifetimeSource> source;
        std::vector<HaylenOwner> children;
        std::vector<std::function<void()>> actions;
    };

    [[nodiscard]] static HaylenOwner encode(std::size_t index, std::uint32_t generation) noexcept;
    [[nodiscard]] std::optional<std::size_t> locate(HaylenOwner owner) const noexcept;
    [[nodiscard]] static ContractError stale();

    Reporter report;
    mutable std::mutex mutex;
    std::vector<Slot> slots;
    std::vector<std::size_t> vacant;
};

} // namespace haylen::core
