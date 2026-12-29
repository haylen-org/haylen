// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b40f547cd55a44256091bd39a64ac379accfda08387bdb200b5c1b4d83f276be`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.NativeView`, which calls the table of its provider. One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that.
class NativeViewClient final {
  public:
    // What a pointer did over the node of a view.
    enum class PointerKind : std::uint32_t {
        Down,
        Move,
        Up,
        Cancel,
        Wheel,
        Enter,
        Leave,
    };

    // What the pointer is.
    enum class PointerDevice : std::uint32_t {
        Mouse,
        Touch,
        Pen,
    };

    // The button of the mouse that a press or a release names.
    enum class PointerButton : std::uint32_t {
        Left,
        Right,
        Middle,
        Back,
        Forward,
    };

    // Where a view takes the focus of the keyboard as the focus of the GUI moves onto its node.
    enum class FocusEntry : std::uint32_t {
        First,
        Last,
    };

    // The modifier keys held down.
    struct Modifiers {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEW_MODIFIERS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeView.Modifiers";

        bool shift{};
        bool control{};
        bool alt{};
        bool super{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewModifiers toC(const Modifiers& value) noexcept {
            HaylenPlatformNativeViewModifiers result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            return result;
        }
        [[nodiscard]] static Modifiers fromC(const HaylenPlatformNativeViewModifiers& value) noexcept {
            Modifiers result;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.next = value.header.next;
            return result;
        }
    };

    // A pointer over the node of a view, in framebuffer pixels from the top left of the view before the transform of its node.
    struct Pointer {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEW_POINTER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeView.Pointer";

        NativeViewClient::PointerKind kind{};
        NativeViewClient::PointerDevice device{};
        std::uint64_t id{};
        haylen::math::Vec2 position{};
        NativeViewClient::PointerButton button{};
        haylen::math::Vec2 scroll{};
        bool precise{};
        NativeViewClient::Modifiers modifiers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewPointer toC(const Pointer& value) noexcept {
            HaylenPlatformNativeViewPointer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.device = static_cast<std::uint32_t>(value.device);
            result.id = value.id;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.button = static_cast<std::uint32_t>(value.button);
            result.scroll = haylen::core::ContractValues::toC(value.scroll);
            result.precise = value.precise;
            result.modifiers = NativeViewClient::Modifiers::toC(value.modifiers);
            return result;
        }
        [[nodiscard]] static Pointer fromC(const HaylenPlatformNativeViewPointer& value) noexcept {
            Pointer result;
            result.kind = static_cast<NativeViewClient::PointerKind>(value.kind);
            result.device = static_cast<NativeViewClient::PointerDevice>(value.device);
            result.id = value.id;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.button = static_cast<NativeViewClient::PointerButton>(value.button);
            result.scroll = haylen::core::ContractValues::fromC(value.scroll);
            result.precise = value.precise;
            result.modifiers = NativeViewClient::Modifiers::fromC(value.modifiers);
            result.next = value.header.next;
            return result;
        }
    };

    // A key that went down, repeated or went up while the node of a view held the focus.
    struct Key {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEW_KEY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeView.Key";

        std::string_view key{};
        bool down{};
        bool repeat{};
        NativeViewClient::Modifiers modifiers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewKey toC(const Key& value) noexcept {
            HaylenPlatformNativeViewKey result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.key = haylen::core::ContractValues::toC(value.key);
            result.down = value.down;
            result.repeat = value.repeat;
            result.modifiers = NativeViewClient::Modifiers::toC(value.modifiers);
            return result;
        }
        [[nodiscard]] static Key fromC(const HaylenPlatformNativeViewKey& value) noexcept {
            Key result;
            result.key = haylen::core::ContractValues::fromC(value.key);
            result.down = value.down;
            result.repeat = value.repeat;
            result.modifiers = NativeViewClient::Modifiers::fromC(value.modifiers);
            result.next = value.header.next;
            return result;
        }
    };

    // Where a view lies in one frame, in framebuffer pixels of the window that shows it.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEW_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeView.Frame";

        haylen::math::Rect2D rect{};
        haylen::math::Vec4 linear{};
        haylen::math::Vec2 translation{};
        haylen::math::Rect2D clip{};
        haylen::math::Vec4 radii{};
        float opacity{};
        bool visible{};
        std::uint32_t layer{};
        std::span<const HaylenRect> touchRegions{};
        bool dragsHorizontally{};
        bool dragsVertically{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewFrame toC(const Frame& value) noexcept {
            HaylenPlatformNativeViewFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.rect = haylen::core::ContractValues::toC(value.rect);
            result.linear = haylen::core::ContractValues::toC(value.linear);
            result.translation = haylen::core::ContractValues::toC(value.translation);
            result.clip = haylen::core::ContractValues::toC(value.clip);
            result.radii = haylen::core::ContractValues::toC(value.radii);
            result.opacity = value.opacity;
            result.visible = value.visible;
            result.layer = value.layer;
            result.touchRegions = value.touchRegions.data();
            result.touchRegionsCount = value.touchRegions.size();
            result.dragsHorizontally = value.dragsHorizontally;
            result.dragsVertically = value.dragsVertically;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformNativeViewFrame& value) noexcept {
            Frame result;
            result.rect = haylen::core::ContractValues::fromC(value.rect);
            result.linear = haylen::core::ContractValues::fromC(value.linear);
            result.translation = haylen::core::ContractValues::fromC(value.translation);
            result.clip = haylen::core::ContractValues::fromC(value.clip);
            result.radii = haylen::core::ContractValues::fromC(value.radii);
            result.opacity = value.opacity;
            result.visible = value.visible;
            result.layer = value.layer;
            result.touchRegions = value.touchRegionsCount == 0 ? std::span<const HaylenRect>() : std::span<const HaylenRect>(value.touchRegions, value.touchRegionsCount);
            result.dragsHorizontally = value.dragsHorizontally;
            result.dragsVertically = value.dragsVertically;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeView";

    NativeViewClient() = default;
    explicit NativeViewClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->update == nullptr) {
            return "the function \"update\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void update(const NativeViewClient::Frame& frame) const {
        const HaylenPlatformNativeViewFrame frameValue = NativeViewClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &frameValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void setParams(std::string_view params) const {
        if (table->setParams == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The view takes no parameters once it is made.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setParams(self, haylen::core::ContractValues::toC(params), failure.getError());
        failure.check(code, kName, "setParams");
    }

    void pointer(const NativeViewClient::Pointer& pointer) const {
        if (table->pointer == nullptr) {
            return;
        }
        const HaylenPlatformNativeViewPointer pointerValue = NativeViewClient::Pointer::toC(pointer);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pointer(self, &pointerValue, failure.getError());
        failure.check(code, kName, "pointer");
    }

    void key(const NativeViewClient::Key& key) const {
        if (table->key == nullptr) {
            return;
        }
        const HaylenPlatformNativeViewKey keyValue = NativeViewClient::Key::toC(key);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->key(self, &keyValue, failure.getError());
        failure.check(code, kName, "key");
    }

    void text(std::string_view text) const noexcept {
        if (table->text == nullptr) {
            return;
        }
        table->text(self, haylen::core::ContractValues::toC(text));
    }

    void focus(NativeViewClient::FocusEntry entry) const noexcept {
        if (table->focus == nullptr) {
            return;
        }
        table->focus(self, static_cast<std::uint32_t>(entry));
    }

    void blur() const noexcept {
        if (table->blur == nullptr) {
            return;
        }
        table->blur(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPlatformNativeViewTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::NativeViewClient::PointerKind> : EnumTable<haylen::platform::NativeViewClient::PointerKind> {
    static constexpr std::array<Entry, 7> kNames{{{"down", Value::Down}, {"move", Value::Move}, {"up", Value::Up}, {"cancel", Value::Cancel}, {"wheel", Value::Wheel}, {"enter", Value::Enter}, {"leave", Value::Leave}}};
};

template <> struct EnumNames<haylen::platform::NativeViewClient::PointerDevice> : EnumTable<haylen::platform::NativeViewClient::PointerDevice> {
    static constexpr std::array<Entry, 3> kNames{{{"mouse", Value::Mouse}, {"touch", Value::Touch}, {"pen", Value::Pen}}};
};

template <> struct EnumNames<haylen::platform::NativeViewClient::PointerButton> : EnumTable<haylen::platform::NativeViewClient::PointerButton> {
    static constexpr std::array<Entry, 5> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"middle", Value::Middle}, {"back", Value::Back}, {"forward", Value::Forward}}};
};

template <> struct EnumNames<haylen::platform::NativeViewClient::FocusEntry> : EnumTable<haylen::platform::NativeViewClient::FocusEntry> {
    static constexpr std::array<Entry, 2> kNames{{{"first", Value::First}, {"last", Value::Last}}};
};

} // namespace haylen::core
