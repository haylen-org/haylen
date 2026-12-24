#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/ai/StateMachine.hpp"
#include "haylen/ai/StateMachinesProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ai {

// The provider of `haylen.ai.StateMachines`, which keeps the state machines of plugins by their handles, with states that are objects of the plugins. A machine ends once it is released or its owner ends.
class StateMachinesService final : public StateMachinesProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const StateMachinesClient::Options& options) override;
    void release(HaylenHandle machine) override;
    void addState(HaylenHandle machine, std::string_view name, MachineStateClient state) override;
    void change(HaylenHandle machine, std::string_view name) override;
    void update(HaylenHandle machine, float deltaSeconds) override;
    [[nodiscard]] std::string_view getCurrent(HaylenHandle machine) override;
    [[nodiscard]] std::string_view getPrevious(HaylenHandle machine) override;
    [[nodiscard]] double getElapsed(HaylenHandle machine) override;

  private:
    // A machine with the owner that ends it and the state that its first update enters. A state may release its machine or end its owner while it runs, so the call that runs keeps the machine until it returns, and no other state of it runs from then on.
    struct Held {
        StateMachine machine;
        core::Lifetime owner;
        std::string initial;
        bool released = false;

        [[nodiscard]] bool isLive() const noexcept {
            return !released && !owner.isEnded();
        }
    };

    // Returns the machine of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] std::shared_ptr<Held> find(HaylenHandle machine);

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::shared_ptr<Held>> machines;
    HaylenHandle next = 1;
};

} // namespace haylen::ai
