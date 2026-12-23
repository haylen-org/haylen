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

#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesProvider.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"

namespace haylen::core {

// The provider of `haylen.core.Lifetimes`, which keeps the owners of the process, each one a `LifetimeSource` of its own. The services of the kernel and of each engine turn an owner into the `Lifetime` of their C++ registrations and release the callbacks of the contract that they keep for it once it ends. A callback of `addEndAction` runs inside the end of its owner, where no caller hears its failure, so the failure goes to the reporter, which hands it to the frame thread. Nothing that leaves before its owner stays behind in the owner: an owner made under another, an action that `removeEndAction` takes out and a callback whose holder lets it go each leave their owner at once.
class LifetimesService final : public LifetimesProvider {
  public:
    using Reporter = std::function<void(std::exception_ptr failure)>;

    explicit LifetimesService(Reporter failures) noexcept : report(std::move(failures)) {}
    ~LifetimesService() override;

    LifetimesService(const LifetimesService&) = delete;
    LifetimesService& operator=(const LifetimesService&) = delete;

    [[nodiscard]] HaylenOwner create(const LifetimesClient::Options& options) override;
    void end(HaylenOwner target) noexcept override;
    void retire(HaylenOwner target) noexcept override;
    void cancelRetirement(HaylenOwner target) noexcept override;
    [[nodiscard]] bool isEnded(HaylenOwner target) noexcept override;
    [[nodiscard]] bool isRetiring(HaylenOwner target) noexcept override;
    [[nodiscard]] HaylenHandle addEndAction(HaylenOwner target, HaylenCallback callback) override;
    void removeEndAction(HaylenHandle action) noexcept override;

    // The number of actions of `addEndAction` that wait for the end of their owners.
    [[nodiscard]] std::size_t getEndActionCount() const noexcept;

    // Returns the lifetime of an owner, which never ends for 0. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended or that the kernel never made.
    [[nodiscard]] Lifetime toLifetime(HaylenOwner owner) const;

    // Runs the action once the owner ends, unless the connection disconnects before, which leaves nothing behind in the owner. Nothing runs for the owner 0, which never ends. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended or that the kernel never made.
    Connection onEnd(HaylenOwner owner, std::function<void()> action);

    // Holds the callback for a registration, which releases it once the owner ends. When the last copy of the holder goes first, the callback is released and the owner keeps nothing of it. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended or that the kernel never made.
    [[nodiscard]] std::shared_ptr<ContractCallback> releaseOnEnd(HaylenOwner owner, ContractCallback callback);

  private:
    // The callback of `releaseOnEnd` with the connection to the end of its owner, which disconnects before the callback is released.
    struct Held {
        ContractCallback callback;
        ScopedConnection ending{};
    };

    // An owner, which the end of the owner it was made under ends through an action of that owner.
    struct Slot {
        std::uint32_t generation = 0;
        std::unique_ptr<LifetimeSource> source;
        std::optional<debug::TrackedObject> counted{};
        ScopedConnection parent{};
    };

    // An action of `addEndAction`, whose handle holds its place and generation as an owner does.
    struct EndAction {
        std::uint32_t generation = 0;
        bool waiting = false;
        ScopedConnection ending{};
    };

    [[nodiscard]] static std::uint64_t encode(std::size_t index, std::uint32_t generation) noexcept;
    [[nodiscard]] static std::optional<std::size_t> decode(std::uint64_t value, std::size_t count) noexcept;
    [[nodiscard]] std::optional<std::size_t> locate(HaylenOwner owner) const noexcept;
    [[nodiscard]] std::optional<std::size_t> locateAction(HaylenHandle action) const noexcept;
    void setRetiring(HaylenOwner target, bool value) noexcept;
    [[nodiscard]] static ContractError stale();

    static debug::ObjectCounter& counter;

    Reporter report;
    mutable std::mutex mutex;
    std::vector<Slot> slots;
    std::vector<std::size_t> vacant;
    std::vector<EndAction> actions;
    std::vector<std::size_t> vacantActions;
};

} // namespace haylen::core
