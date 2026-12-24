#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::graphics3d {

// Handle to a `visibility3d` component, which tells when a box around its node comes on the screen and when it leaves it, such as for an enemy that acts only while the player may see it, as `docs/3d/paths.md` describes. Every method throws as `nodes::Component` does for a component that is gone.
class Visibility3D final {
  public:
    // What the component tells, which `onEnter` and `onExit` hear.
    enum class Event : std::uint8_t {
        Enter,
        Exit,
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Visibility3D(nodes::Component visibility);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Whether a view of the last frame that drew saw the box.
    [[nodiscard]] bool isOnScreen() const;

    // Call the slot at the start of the frame after the first one that saw the box, and after the first one that no longer saw it.
    core::Connection onEnter(core::Signal<>::Slot slot, core::Signal<>::Options options = {}) const;
    core::Connection onExit(core::Signal<>::Slot slot, core::Signal<>::Options options = {}) const;

  private:
    nodes::Component component;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Visibility3D::Event> : EnumTable<haylen::graphics3d::Visibility3D::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"enter", Value::Enter}, {"exit", Value::Exit}}};
};

} // namespace haylen::core
