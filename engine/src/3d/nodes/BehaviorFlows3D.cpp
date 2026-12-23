#include "3d/nodes/BehaviorFlows3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

class BehaviorFlows3D::SequenceOperation final : public BehaviorOperation3D {
  public:
    explicit SequenceOperation(std::size_t flows) noexcept : count(flows) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        for (std::size_t flow = 0; flow < count; ++flow) {
            call.follow(flow);
        }
    }

  private:
    std::size_t count = 0;
};

class BehaviorFlows3D::BranchOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        call.follow(call.getInput(0).getBool() ? 0 : 1);
    }
};

// The first flow is the default, and the ones after it belong to the cases in their order.
class BehaviorFlows3D::SwitchOperation final : public BehaviorOperation3D {
  public:
    explicit SwitchOperation(std::vector<std::int32_t> values) noexcept : cases(std::move(values)) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const auto position = std::ranges::find(cases, call.getInput(0).getInt());
        call.follow(position != cases.end() ? static_cast<std::size_t>(position - cases.begin()) + 1 : 0);
    }

  private:
    std::vector<std::int32_t> cases;
};

class BehaviorFlows3D::WhileOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        if (!call.getInput(0).getBool()) {
            call.follow(1);
            return;
        }

        call.follow(0);
        call.resume(0);
    }
};

// The step 1 follows a round of the loop.
class BehaviorFlows3D::ForOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t step) const override {
        const std::int32_t index = step == 0 ? call.getInput(0).getInt() : call.getOutput(0).getInt() + 1;
        call.setOutput(0, BehaviorValue3D::fromInt(index));
        if (index >= call.getInput(1).getInt()) {
            call.follow(1);
            return;
        }

        call.follow(0);
        call.resume(1);
    }
};

class BehaviorFlows3D::DoOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t) const override {
        if (entry == 1) {
            call.setOutput(0, BehaviorValue3D::fromInt(0));
            return;
        }

        const std::int32_t count = call.getOutput(0).getInt();
        if (count < call.getInput(0).getInt()) {
            call.setOutput(0, BehaviorValue3D::fromInt(count + 1));
            call.follow(0);
        }
    }
};

// The state holds one bit for each flow that the gate used.
class BehaviorFlows3D::GateOperation final : public BehaviorOperation3D {
  public:
    static constexpr std::size_t kBits = 64;

    GateOperation(std::size_t flows, bool random, bool loop) noexcept : count(flows), isRandom(random), isLoop(loop) {}

    void activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t) const override {
        if (entry == 1) {
            reset(call);
            call.setOutput(0, BehaviorValue3D::fromInt(-1));
            return;
        }

        std::size_t left = countLeft(call);
        if (left == 0 && isLoop) {
            reset(call);
            left = count;
        }

        if (left == 0) {
            return;
        }

        std::size_t skipped = isRandom ? static_cast<std::size_t>(call.getPlayer().getRandom().nextU64() % left) : 0;
        std::size_t flow = 0;
        while (isUsed(call, flow) || skipped > 0) {
            skipped -= isUsed(call, flow) ? 0U : 1U;
            ++flow;
        }

        std::int64_t& word = call.getState(flow / kBits);
        word = std::bit_cast<std::int64_t>(std::bit_cast<std::uint64_t>(word) | (std::uint64_t{1} << (flow % kBits)));
        call.setOutput(0, BehaviorValue3D::fromInt(static_cast<std::int32_t>(flow)));
        call.follow(flow);
    }

  private:
    [[nodiscard]] static bool isUsed(BehaviorCall3D& call, std::size_t flow) {
        return ((std::bit_cast<std::uint64_t>(call.getState(flow / kBits)) >> (flow % kBits)) & 1U) != 0;
    }

    [[nodiscard]] std::size_t countLeft(BehaviorCall3D& call) const {
        std::size_t used = 0;
        for (std::size_t word = 0; word * kBits < count; ++word) {
            used += static_cast<std::size_t>(std::popcount(std::bit_cast<std::uint64_t>(call.getState(word))));
        }

        return count - used;
    }

    void reset(BehaviorCall3D& call) const {
        for (std::size_t word = 0; word * kBits < count; ++word) {
            call.getState(word) = 0;
        }
    }

    std::size_t count = 0;
    bool isRandom = false;
    bool isLoop = false;
};

// The entry after the inputs resets them, and the state holds one bit for each input that arrived.
class BehaviorFlows3D::WaitOperation final : public BehaviorOperation3D {
  public:
    static constexpr std::int32_t kMaxInputs = 64;

    explicit WaitOperation(std::int32_t inputs) noexcept : count(inputs) {}

    void activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t) const override {
        std::int64_t& state = call.getState(0);
        const bool isReset = entry == static_cast<std::size_t>(count);
        const std::uint64_t arrived = isReset ? 0 : std::bit_cast<std::uint64_t>(state) | (std::uint64_t{1} << entry);
        state = std::bit_cast<std::int64_t>(arrived);
        const std::int32_t remaining = count - std::popcount(arrived);
        call.setOutput(0, BehaviorValue3D::fromInt(remaining));
        if (!isReset) {
            call.follow(remaining == 0 ? 1 : 0);
        }
    }

  private:
    std::int32_t count = 0;
};

// The state holds the time of the last flow that passed, which counts once the output is a number.
class BehaviorFlows3D::ThrottleOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t) const override {
        if (entry == 1) {
            call.setOutput(0, BehaviorValue3D::getDefault(BehaviorValue3D::Type::Float));
            return;
        }

        const double duration = call.getInput(0).getFloat();
        if (!std::isfinite(duration) || duration < 0.0) {
            call.follow(1);
            return;
        }

        const double now = call.getPlayer().getTime();
        const double elapsed = now - std::bit_cast<double>(call.getState(0));
        if (!std::isnan(call.getOutput(0).getFloat()) && duration > elapsed) {
            call.setOutput(0, BehaviorValue3D::fromFloat(duration - elapsed));
            return;
        }

        call.getState(0) = std::bit_cast<std::int64_t>(now);
        call.setOutput(0, BehaviorValue3D::fromFloat(0.0));
        call.follow(0);
    }
};

class BehaviorFlows3D::DelayOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t) const override {
        if (entry == 1) {
            call.setOutput(0, BehaviorValue3D::fromReference({}));
            call.getPlayer().cancelDelays(call.getNode());
            return;
        }

        const BehaviorReference3D delay = call.getPlayer().addDelay(call.getNode(), call.getInput(0).getFloat(), call.getFlow(2));
        if (delay.isNull()) {
            call.follow(1);
            return;
        }

        call.setOutput(0, BehaviorValue3D::fromReference(delay));
        call.follow(0);
    }
};

class BehaviorFlows3D::CancelOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        call.getPlayer().cancelDelay(call.getInput(0).reference);
        call.follow(0);
    }
};

void BehaviorFlows3D::addTo(BehaviorOperations3D& operations) {
    operations.addBuiltIn({}, "flow/sequence", makeSequence);
    operations.addBuiltIn({}, "flow/branch", makeBranch);
    operations.addBuiltIn({}, "flow/switch", makeSwitch);
    operations.addBuiltIn({}, "flow/while", makeWhile);
    operations.addBuiltIn({}, "flow/for", makeFor);
    operations.addBuiltIn({}, "flow/doN", makeDo);
    operations.addBuiltIn({}, "flow/multiGate", makeGate);
    operations.addBuiltIn({}, "flow/waitAll", makeWait);
    operations.addBuiltIn({}, "flow/throttle", makeThrottle);
    operations.addBuiltIn({}, "flow/setDelay", makeDelay);
    operations.addBuiltIn({}, "flow/cancelDelay", makeCancel);
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeSequence(BehaviorSetup3D& setup) {
    const std::vector<std::string> flows = setup.getFlowIds();
    setup.addEntry("in");
    for (const std::string& flow : flows) {
        setup.addFlow(flow);
    }

    return std::make_unique<SequenceOperation>(flows.size());
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeBranch(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("condition", BehaviorValue3D::Type::Bool);
    setup.addFlow("true");
    setup.addFlow("false");
    return std::make_unique<BranchOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeSwitch(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("selection", BehaviorValue3D::Type::Int);
    setup.addFlow("default");
    std::vector<std::int32_t> cases;
    for (const std::int32_t value : setup.readInts("cases").value_or(std::vector<std::int32_t>())) {
        if (std::ranges::find(cases, value) == cases.end()) {
            setup.addFlow(std::to_string(value));
            cases.push_back(value);
        }
    }

    return std::make_unique<SwitchOperation>(std::move(cases));
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeWhile(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("condition", BehaviorValue3D::Type::Bool);
    setup.addFlow("loopBody");
    setup.addFlow("completed");
    return std::make_unique<WhileOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeFor(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("startIndex", BehaviorValue3D::Type::Int);
    setup.addInput("endIndex", BehaviorValue3D::Type::Int);
    setup.addFlow("loopBody");
    setup.addFlow("completed");
    setup.addOutput("index", BehaviorGraphData3D::Constant{.value = BehaviorValue3D::fromInt(setup.readInt("initialIndex").value_or(0))});
    return std::make_unique<ForOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeDo(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addEntry("reset");
    setup.addInput("n", BehaviorValue3D::Type::Int);
    setup.addFlow("out");
    setup.addOutput("currentCount", BehaviorValue3D::Type::Int);
    return std::make_unique<DoOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeGate(BehaviorSetup3D& setup) {
    const std::optional<bool> isRandom = setup.readBool("isRandom");
    const std::optional<bool> isLoop = setup.readBool("isLoop");
    const bool isValid = isRandom && isLoop;
    const std::vector<std::string> flows = setup.getFlowIds();
    setup.addEntry("in");
    setup.addEntry("reset");
    for (const std::string& flow : flows) {
        setup.addFlow(flow);
    }

    setup.addOutput("lastIndex", BehaviorGraphData3D::Constant{.value = BehaviorValue3D::fromInt(-1)});
    setup.setStateSize((flows.size() + GateOperation::kBits - 1) / GateOperation::kBits);
    return std::make_unique<GateOperation>(flows.size(), isValid && *isRandom, isValid && *isLoop);
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeWait(BehaviorSetup3D& setup) {
    const std::int32_t written = setup.readInt("inputFlows").value_or(0);
    const std::int32_t count = written < 0 || written > WaitOperation::kMaxInputs ? 0 : written;
    for (std::int32_t input = 0; input < count; ++input) {
        setup.addEntry(std::to_string(input));
    }

    setup.addEntry("reset");
    setup.addFlow("out");
    setup.addFlow("completed");
    setup.addOutput("remainingInputs", BehaviorGraphData3D::Constant{.value = BehaviorValue3D::fromInt(count)});
    setup.setStateSize(1);
    return std::make_unique<WaitOperation>(count);
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeThrottle(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addEntry("reset");
    setup.addInput("duration", BehaviorValue3D::Type::Float);
    setup.addFlow("out");
    setup.addFlow("err");
    setup.addOutput("lastRemainingTime", BehaviorValue3D::Type::Float);
    setup.setStateSize(1);
    return std::make_unique<ThrottleOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeDelay(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addEntry("cancel");
    setup.addInput("duration", BehaviorValue3D::Type::Float);
    setup.addFlow("out");
    setup.addFlow("err");
    setup.addFlow("done");
    setup.addOutput("lastDelay", BehaviorValue3D::Type::Ref);
    return std::make_unique<DelayOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorFlows3D::makeCancel(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("delay", BehaviorValue3D::Type::Ref);
    setup.addFlow("out");
    return std::make_unique<CancelOperation>();
}

} // namespace haylen::nodes3d
