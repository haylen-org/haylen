#pragma once

#include <memory>

#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"

namespace haylen::nodes3d {

// The operations of `KHR_interactivity` that lead the execution of a graph: the branches, the loops, the gates and the delays.
class BehaviorFlows3D final {
  public:
    static void addTo(BehaviorOperations3D& operations);

  private:
    class SequenceOperation;
    class BranchOperation;
    class SwitchOperation;
    class WhileOperation;
    class ForOperation;
    class DoOperation;
    class GateOperation;
    class WaitOperation;
    class ThrottleOperation;
    class DelayOperation;
    class CancelOperation;

    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSequence(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeBranch(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSwitch(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeWhile(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeFor(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeDo(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeGate(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeWait(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeThrottle(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeDelay(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeCancel(BehaviorSetup3D& setup);
};

} // namespace haylen::nodes3d
