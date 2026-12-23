#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::ui {

// The scopes of the items that the GUIs draw in a frame: the ids that every node, row and part pushes, so an item keeps its id from frame to frame while its place among its scopes stays, and the scopes whose items are disabled. It also keeps the values that items carry from frame to frame, such as where the knob of a toggle slides, and the item that is active. Its storage is reused by the next frames, so a frame that draws what the frame before drew allocates nothing.
class ItemStack final {
  public:
    using Id = std::uint32_t;

    // Forgets the scopes that a frame which failed while it drew left open and the values that no item asked for in the frame before.
    void beginFrame() noexcept;

    // Pushes a scope of ids named by a word, a number or an object, inside the scope that was pushed last, and pops it.
    void pushId(std::string_view name);
    void pushId(const char* name) {
        pushId(std::string_view(name));
    }
    void pushId(int number);
    void pushId(const void* object);
    void popId();

    // The id of an item named by a word, a number or an object inside the scope that was pushed last, which is never 0.
    [[nodiscard]] Id getId(std::string_view name) const noexcept;
    [[nodiscard]] Id getId(const char* name) const noexcept {
        return getId(std::string_view(name));
    }
    [[nodiscard]] Id getId(int number) const noexcept;
    [[nodiscard]] Id getId(const void* object) const noexcept;

    // Opens a scope whose items are disabled when `disabled` is true or a scope around it disables them, and closes it. The items of a scope that disables them draw at `opacity`, once, however many scopes inside it disable them again.
    void beginDisabled(bool disabled, float opacity);
    void endDisabled();

    [[nodiscard]] bool isDisabled() const noexcept {
        return !disabledScopes.empty() && disabledScopes.back().disabled;
    }

    // The opacity that the disabled scopes around the items being drawn give them, 1 outside every disabled scope.
    [[nodiscard]] float getOpacity() const noexcept {
        return disabledScopes.empty() ? 1.0F : disabledScopes.back().opacity;
    }

    // The value that an item keeps while it asks for it in every frame, which starts at `initial` for an item that did not ask in the frame before, such as one that shows again. The reference stays valid until another item asks for a value it has not kept yet.
    [[nodiscard]] float& getValue(Id item, float initial);

    // The item that holds the keyboard while it edits, such as a text field, or 0 without one. An item stays active while it calls `keepActive` in every frame it draws, and a frame that begins after one where it did not lets it go.
    void setActive(Id item) noexcept;
    void keepActive(Id item) noexcept;
    void clearActive() noexcept;
    [[nodiscard]] Id getActive() const noexcept {
        return active;
    }

  private:
    struct DisabledScope {
        bool disabled = false;
        float opacity = 1.0F;
    };

    struct Value {
        Id item = 0;
        float amount = 0.0F;
        bool asked = false;
    };

    [[nodiscard]] core::Fnv1a<Id> getSeed() const noexcept;

    // The id that a hash names, which is never 0, since 0 names no item.
    [[nodiscard]] static Id toId(const core::Fnv1a<Id>& hash) noexcept;

    std::vector<Id> idScopes;
    std::vector<DisabledScope> disabledScopes;
    std::vector<Value> values;
    Id active = 0;
    bool activeKept = false;
};

} // namespace haylen::ui
