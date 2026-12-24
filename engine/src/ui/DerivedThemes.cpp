#include "ui/DerivedThemes.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <format>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::ui {

// The way from base to base is no longer than the themes that have one, so a circle among other themes ends it too.
void DerivedThemes::requireNoCircle(const Stack& stack, std::string_view name, std::string_view base) const {
    if (name == base) {
        return;
    }

    const Shared* found = stack.find(base);
    Shared current = found != nullptr ? *found : nullptr;
    for (std::size_t step = 0; step < themes.size() && current != nullptr; ++step) {
        const Derived* derived = find(current);
        if (derived == nullptr) {
            return;
        }

        if (derived->base == name) {
            throw std::invalid_argument(std::format("The theme \"{}\" cannot start from the theme \"{}\", which starts from \"{}\" itself. Give one of them another base.", name, base, name));
        }

        current = findBase(stack, *derived);
    }
}

void DerivedThemes::add(Shared theme, Shared from, const core::JsonReader& definition, std::string base, core::Connection connection) {
    auto derived = std::make_unique<Derived>(Derived{.theme = std::move(theme), .from = std::move(from), .definition = definition.getValue(), .reader = definition, .base = std::move(base), .connection = std::move(connection)});
    derived->reader = definition.over(derived->definition);
    themes.push_back(std::move(derived));
}

void DerivedThemes::follow(Stack& stack, const Builder& build) {
    std::erase_if(themes, [](const std::unique_ptr<Derived>& derived) { return !derived->connection.isConnected(); });
    for (const std::unique_ptr<Derived>& derived : themes) {
        derived->visit = Visit::Waiting;
    }

    for (const std::unique_ptr<Derived>& derived : themes) {
        rebuild(stack, build, *derived);
    }
}

// The bases build first, however many there are. A theme that is reached again while its own bases build starts from itself, which happens once a theme that covered another one leaves, and it keeps its look.
void DerivedThemes::rebuild(Stack& stack, const Builder& build, Derived& derived) {
    if (derived.visit != Visit::Waiting) {
        return;
    }

    derived.visit = Visit::Open;
    Shared base = findBase(stack, derived);
    bool circle = false;
    if (Derived* beneath = base != nullptr ? find(base) : nullptr) {
        circle = beneath->visit == Visit::Open;
        rebuild(stack, build, *beneath);
        base = circle ? nullptr : beneath->theme;
    }

    derived.visit = Visit::Done;
    if (base == derived.from) {
        return;
    }

    derived.from = base;
    if (base == nullptr) {
        tellBaseLeft(derived, circle);
        return;
    }

    try {
        auto built = std::make_shared<const Theme>(build(derived.reader, *base));
        stack.replace(derived.theme, built);
        derived.theme = std::move(built);
    } catch (const std::exception& failure) {
        core::Log::error("The theme \"{}\" keeps its look, since it does not build on the theme \"{}\" that changed. {}", derived.theme->getName(), derived.base, core::ExceptionText::describe(failure));
    }
}

void DerivedThemes::tellBaseLeft(const Derived& derived, bool circle) {
    const std::string& name = derived.theme->getName();
    if (circle) {
        core::Log::warning("The theme \"{}\" keeps its look, since the theme \"{}\" that it starts from starts from \"{}\" itself. Give one of them another base.", name, derived.base, name);
    } else if (derived.base != name) {
        core::Log::warning("The theme \"{}\" keeps its look, since the theme \"{}\" that it starts from left. It follows the next theme of that name.", name, derived.base);
    }
}

DerivedThemes::Derived* DerivedThemes::find(const Shared& theme) const noexcept {
    const auto found = std::ranges::find_if(themes, [&theme](const std::unique_ptr<Derived>& derived) { return derived->theme == theme; });
    return found != themes.end() ? found->get() : nullptr;
}

DerivedThemes::Shared DerivedThemes::findBase(const Stack& stack, const Derived& derived) {
    const bool covers = derived.base == derived.theme->getName();
    const Shared* found = covers ? stack.findUnder(derived.theme) : stack.find(derived.base);
    return found != nullptr ? *found : nullptr;
}

} // namespace haylen::ui
