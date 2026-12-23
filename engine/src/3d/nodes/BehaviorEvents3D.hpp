#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"

namespace haylen::nodes3d {

// The operations of `KHR_interactivity` that hear and send events and write messages, with the events of `KHR_node_selectability` and `KHR_node_hoverability`.
class BehaviorEvents3D final {
  public:
    static void addTo(BehaviorOperations3D& operations);

  private:
    class HearOperation;
    class StopOperation;
    class SendOperation;
    class LogOperation;

    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeStart(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeTick(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeReceive(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSelect(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeHover(BehaviorSetup3D& setup, BehaviorGraph3D::Trigger::Kind kind);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeStop(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSend(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeLog(BehaviorSetup3D& setup);

    // Makes the node hear a node of the file that its configuration names, or nothing without a valid one.
    static void hearNode(BehaviorSetup3D& setup, BehaviorGraph3D::Trigger::Kind kind);

    // Declares the output of the event and the flow of a node that hears one, after its other outputs.
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> hear(BehaviorSetup3D& setup);
};

} // namespace haylen::nodes3d
