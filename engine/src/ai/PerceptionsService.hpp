#pragma once

#include <map>
#include <memory>
#include <vector>

#include "haylen/ai/Perception.hpp"
#include "haylen/ai/PerceptionsProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ai {

// The provider of `haylen.ai.Perceptions`, which keeps the perceptions of the agents of plugins by their handles. A perception ends once it is released or its owner ends.
class PerceptionsService final : public PerceptionsProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const PerceptionsClient::Options& options) override;
    void release(HaylenHandle perception) override;
    void report(HaylenHandle perception, const PerceptionsClient::Stimulus& stimulus) override;
    void update(HaylenHandle perception, float seconds, HaylenSink events) override;
    void getRecords(HaylenHandle perception, HaylenSink records) override;
    [[nodiscard]] bool forget(HaylenHandle perception, std::uint64_t target) override;
    void shiftOrigin(HaylenHandle perception, math::DVec3 offset) override;

  private:
    // A perception with the owner that ends it.
    struct Held {
        std::unique_ptr<Perception> perception;
        core::Lifetime owner;
    };

    // Returns the perception of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] Perception& find(HaylenHandle perception);

    [[nodiscard]] static PerceptionsClient::Record toRecord(const Perception::Record& record) noexcept;

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, Held> perceptions;
    HaylenHandle next = 1;

    // The events and the records that a call hands its sink, which take these buffers while the sink runs, so calls that repeat allocate nothing.
    std::vector<Perception::Event> eventBuffer;
    std::vector<Perception::Record> recordBuffer;
};

} // namespace haylen::ai
