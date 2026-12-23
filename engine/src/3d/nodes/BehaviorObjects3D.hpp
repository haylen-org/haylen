#pragma once

#include <cstddef>
#include <memory>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorPointer3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// The operations of `KHR_interactivity` that read and change what a graph acts on: its own variables, the properties of the object model by their pointers, and the animations.
class BehaviorObjects3D final {
  public:
    static void addTo(BehaviorOperations3D& operations);

  private:
    class GetVariableOperation;
    class SetVariableOperation;
    class MoveVariableOperation;
    class GetPropertyOperation;
    class SetPropertyOperation;
    class MovePropertyOperation;
    class StartOperation;
    class StopOperation;
    class StopAtOperation;

    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeGetVariable(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSetVariable(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeMoveVariable(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeGetProperty(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSetProperty(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeMoveProperty(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeStart(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeStop(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeStopAt(BehaviorSetup3D& setup);

    // The pointer and the type of its property that the configuration of a node gives.
    [[nodiscard]] static BehaviorPointer3D readPointer(const BehaviorSetup3D& setup);
    [[nodiscard]] static BehaviorValue3D::Type readType(const BehaviorSetup3D& setup);

    // Declares the inputs of a motion after the ones that name what moves, and refuses a type whose values nothing lies between.
    static void addMotion(BehaviorSetup3D& setup, BehaviorValue3D::Type type);

    // Reads the motion of a node whose target value is the input `value`.
    [[nodiscard]] static BehaviorPlayer3D::Motion readMotion(BehaviorCall3D& call, std::size_t value, bool slerp);
};

} // namespace haylen::nodes3d
