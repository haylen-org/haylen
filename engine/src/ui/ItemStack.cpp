#include "haylen/ui/ItemStack.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <stdexcept>

namespace haylen::ui {

void ItemStack::beginFrame() noexcept {
    idScopes.clear();
    disabledScopes.clear();
    if (!activeKept) {
        active = 0;
    }

    activeKept = false;

    std::erase_if(values, [](const Value& value) { return !value.asked; });
    for (Value& value : values) {
        value.asked = false;
    }
}

void ItemStack::pushId(std::string_view name) {
    idScopes.push_back(getId(name));
}

void ItemStack::pushId(int number) {
    idScopes.push_back(getId(number));
}

void ItemStack::pushId(const void* object) {
    idScopes.push_back(getId(object));
}

void ItemStack::popId() {
    if (idScopes.empty()) {
        throw std::logic_error("A scope of ids of the UI closed without being opened.");
    }

    idScopes.pop_back();
}

ItemStack::Id ItemStack::getId(std::string_view name) const noexcept {
    core::Fnv1a<Id> hash = getSeed();
    hash.mix(name);
    return toId(hash);
}

ItemStack::Id ItemStack::getId(int number) const noexcept {
    core::Fnv1a<Id> hash = getSeed();
    hash.mix(static_cast<Id>(number));
    return toId(hash);
}

// An object mixes its address in two halves, so the id is the same whatever the width of an address.
ItemStack::Id ItemStack::getId(const void* object) const noexcept {
    const auto address = static_cast<std::uint64_t>(std::bit_cast<std::uintptr_t>(object));
    core::Fnv1a<Id> hash = getSeed();
    hash.mix(static_cast<Id>(address));
    hash.mix(static_cast<Id>(address >> 32U));
    return toId(hash);
}

void ItemStack::beginDisabled(bool disabled, float opacity) {
    const bool outer = isDisabled();
    const float shown = getOpacity();
    disabledScopes.push_back({.disabled = outer || disabled, .opacity = disabled && !outer ? shown * opacity : shown});
}

void ItemStack::endDisabled() {
    if (disabledScopes.empty()) {
        throw std::logic_error("A disabled scope of the UI closed without being opened.");
    }

    disabledScopes.pop_back();
}

float& ItemStack::getValue(Id item, float initial) {
    const auto found = std::ranges::lower_bound(values, item, {}, &Value::item);
    if (found != values.end() && found->item == item) {
        found->asked = true;
        return found->amount;
    }

    return values.insert(found, {.item = item, .amount = initial, .asked = true})->amount;
}

void ItemStack::setActive(Id item) noexcept {
    active = item;
    activeKept = item != 0;
}

void ItemStack::keepActive(Id item) noexcept {
    activeKept = activeKept || (item != 0 && item == active);
}

void ItemStack::clearActive() noexcept {
    active = 0;
    activeKept = false;
}

core::Fnv1a<ItemStack::Id> ItemStack::getSeed() const noexcept {
    return idScopes.empty() ? core::Fnv1a<Id>() : core::Fnv1a<Id>(idScopes.back());
}

ItemStack::Id ItemStack::toId(const core::Fnv1a<Id>& hash) noexcept {
    return hash.getValue() == 0 ? 1 : hash.getValue();
}

} // namespace haylen::ui
