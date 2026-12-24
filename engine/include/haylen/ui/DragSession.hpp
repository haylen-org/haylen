#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

class Backend;
class Component;

// The one drag and drop of the UI, which every GUI shares, so a payload moves between the nodes of one GUI or of several. The pointer drags a payload while the press of its source holds it and drops it where the press lets go, in the next frame, so every target hears the drop whether it draws before or after the source, while a press that the system cancels, that the lost focus ends or whose source leaves drops nothing. The keyboard, gamepads, remotes and screen readers carry a payload through the focus until accept drops it on a target, cancel puts it back or its source stops drawing.
class DragSession final {
  public:
    // How the payload moves: the pointer drags it, or the focus carries it.
    enum class Device : std::uint8_t {
        Pointer,
        Focus,
    };

    // What moves: its type, which targets accept by name, the id of the node it left, the entry of that node, such as an item of a list or the node itself, and the picture that shows while the pointer drags it.
    struct Payload {
        std::string type;
        std::string source;
        std::string item;
        std::string image;
    };

    // A payload that a source names without owning its text, which the session copies into storage it reuses.
    struct PayloadView {
        std::string_view type{};
        std::string_view source{};
        std::string_view item{};
        std::string_view image{};
    };

    // The press that drags a payload: the backend whose pointer makes it, where it went down and where it is, and the corner of the place that the payload left, which moves as the area around it scrolls.
    struct Pull {
        const Backend& backend;
        math::Vec2 start;
        math::Vec2 position;
        math::Vec2 home;
    };

    // Keeps the drag of the pointer while the press of its source holds it in every frame, and lets go of it where the press ended. Holding the same payload again allocates nothing.
    void hold(const Component& source, const PayloadView& value, const Pull& pull);
    void release(math::Vec2 pressPosition) noexcept;

    // Starts to carry a payload through the focus.
    void carry(const PayloadView& value);

    // Ends the drag without a drop, such as when cancel puts a carried payload back or its source stops drawing.
    void cancel() noexcept;

    // Ends the drag that the pointer of a backend makes, such as once its surface stops drawing.
    void leave(const Backend& backend) noexcept;

    // Starts a frame of a backend, which follows the drag of its own pointer alone: a drag whose source no longer holds it or whose press was cancelled ends, and one whose pointer lifted lets go where it lifted.
    void advance(const Backend& backend) noexcept;

    [[nodiscard]] bool isActive() const noexcept {
        return active;
    }
    [[nodiscard]] bool isDragged() const noexcept {
        return active && device == Device::Pointer;
    }
    [[nodiscard]] bool isCarried() const noexcept {
        return active && device == Device::Focus;
    }
    [[nodiscard]] Device getDevice() const noexcept {
        return device;
    }
    [[nodiscard]] const Payload& getPayload() const noexcept {
        return payload;
    }

    // Where the press of a drag of the pointer went down and where the pointer holds the payload now, in UI units.
    [[nodiscard]] math::Vec2 getStart() const noexcept {
        return start;
    }
    [[nodiscard]] math::Vec2 getPosition() const noexcept {
        return position;
    }

    // How far the pointer took an entry of a source from the place it left, by the point that the press went down on, or nothing for any other entry.
    [[nodiscard]] std::optional<math::Vec2> findOffset(const Component& source, std::string_view item) const noexcept;

    // Whether the payload left a node, or one entry of a node.
    [[nodiscard]] bool isFrom(std::string_view source) const noexcept {
        return active && payload.source == source;
    }
    [[nodiscard]] bool isFrom(std::string_view source, std::string_view item) const noexcept {
        return isFrom(source) && payload.item == item;
    }

    // Whether a target that accepts the types it names takes the payload.
    [[nodiscard]] bool isAcceptedBy(std::span<const std::string> types) const noexcept;

    // Whether the pointer let go of the drag in the last frame and no target took it yet, which the first target under the pointer takes in this frame.
    [[nodiscard]] bool isDropping() const noexcept {
        return isDragged() && released && !delivered;
    }

    // The target that hears the drop takes it, which ends a carried payload at once and a dragged one at the next frame.
    void takeDrop() noexcept;

  private:
    Payload payload;
    math::Vec2 start;
    math::Vec2 position;
    Device device = Device::Pointer;
    const Backend* dragging = nullptr;
    const Component* holder = nullptr;
    math::Vec2 grab;
    math::Vec2 offset;
    bool active = false;
    bool held = false;
    bool releasing = false;
    bool released = false;
    bool delivered = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::DragSession::Device> : EnumTable<ui::DragSession::Device> {
    static constexpr std::array<Entry, 2> kNames{{{"pointer", Value::Pointer}, {"focus", Value::Focus}}};
};

} // namespace haylen::core
