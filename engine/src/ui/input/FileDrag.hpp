#pragma once

#include <memory>
#include <span>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"

namespace haylen::ui {

class Gui;

// The files that the person drags from the system over the GUIs, which the innermost node under them that listens to `filesDrop` takes. The node hears them come over it, move over it, leave it and drop on it.
class FileDrag final {
  public:
    // The files moved over the target, or over no node that takes files, where the point is in design units.
    void move(const GuiLayer::FileTarget& target, math::Vec2 point);

    // The files left the window, or fell where no node takes them.
    void leave();

    // Drops the files on the target and returns whether it took them. A platform that tells of a drag only as it drops lets the files come over the target first.
    [[nodiscard]] bool drop(const GuiLayer::FileTarget& target, std::span<const core::Engine::FilesDropped::File> files, math::Vec2 point);

  private:
    std::weak_ptr<Gui> gui;
    NodeHandle node;
    math::Vec2 last;
};

} // namespace haylen::ui
