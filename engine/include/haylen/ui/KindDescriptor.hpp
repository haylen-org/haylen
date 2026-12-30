#pragma once

#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

class Component;
class PropertyReader;

// Describes one kind of node, such as `slider`: each property with how JSON and Lua tables set it, how it reads back and what a change of it invalidates, the parts that its style names, the values of the style that it declares for itself, the states of its own and the events it reports. The descriptor of its C++ type in the type registry of the engine holds the properties whose values a variant holds, so the inspector and tweens reach them by name. `KindBuilder` writes it through the static method `describe` of the class of the kind.
class KindDescriptor final {
  public:
    // How a property reads and what tools do with it.
    struct Options {
        // What a change of the property makes the GUI work out again.
        Invalidation invalidation{};

        // The values a number takes, where an infinite end leaves that side open.
        double min = -std::numeric_limits<double>::infinity();
        double max = std::numeric_limits<double>::infinity();

        // The unit that people read next to the value, such as `seconds`.
        std::string unit{};

        // The marks of the property in the type registry: `inspect` shows it in the inspector and `animate` lets tweens animate it by name.
        core::TypeDescriptor::Flags flags{};

        // The group that tools show the property in, such as `Layout`, and the sentence they show next to it, which the type registry keeps with the property.
        std::string group{};
        std::string hint{};

        // Whether the person changes the property by using the node, such as the value of a slider, which a collection cell keeps in the field of its item.
        bool player = false;

        // Whether the node alone sets the property, such as the diagnostics of a code editor, so a tree or a change that sets it is refused.
        bool readOnly = false;
    };

    class Property final {
      public:
        // Reads the property from the values of the reader into the node when the values hold it.
        using Reader = void (*)(const Property& property, PropertyReader& reader, Component& component);

        // Writes the current value of the property under its name, or leaves it out when the node holds no value for it.
        using Writer = void (*)(const Property& property, const Component& component, core::Json& properties);

        Property(std::string propertyName, Options propertyOptions, Reader propertyReader, Writer propertyWriter, const void* propertyContext);

        [[nodiscard]] const std::string& getName() const noexcept {
            return name;
        }
        [[nodiscard]] const Options& getOptions() const noexcept {
            return options;
        }
        [[nodiscard]] Invalidation getInvalidation() const noexcept {
            return options.invalidation;
        }

        // What the description of the property hands its reader and writer, such as the names of a choice.
        [[nodiscard]] const void* getContext() const noexcept {
            return context;
        }

        void read(PropertyReader& values, Component& component) const {
            readValue(*this, values, component);
        }
        void write(const Component& component, core::Json& values) const {
            writeValue(*this, component, values);
        }

      private:
        friend class KindDescriptor;

        std::string name;
        Options options;
        Reader readValue;
        Writer writeValue;
        const void* context;
    };

    // The tokens of the theme that the nodes of the kind read while they are measured, arranged and drawn, and the number of the changes of the theme that changed one of them or the component style of the kind and of the hot reloads that changed the kind, which a node compares with the revision it resolved its style at.
    struct ThemeUse {
        Theme::Tokens reads;
        std::uint64_t revision = 0;
    };

    // The base is the description of what every kind shares, which the description of `Component` holds, or null for that description itself.
    KindDescriptor(std::string kindName, const KindDescriptor* baseKind);

    KindDescriptor(const KindDescriptor&) = delete;
    KindDescriptor& operator=(const KindDescriptor&) = delete;

    // The short name of the kind, such as `slider`.
    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }

    // The name that trees, themes and scripts write for the kind, which is its short name, or its full one while a kind of an app or a plugin answers the short one.
    [[nodiscard]] const std::string& getKey() const noexcept {
        return covered ? fullName : name;
    }

    // Whether the kind belongs to the engine or replaces one of the engine, so its full name, such as `haylen.slider`, always means it.
    [[nodiscard]] bool isBuiltIn() const noexcept {
        return !fullName.empty();
    }
    [[nodiscard]] const std::string& getFullName() const noexcept {
        return fullName;
    }
    [[nodiscard]] const KindDescriptor* getBase() const noexcept {
        return base;
    }

    // The descriptor of the C++ type of the kind in the type registry, such as `Slider`.
    [[nodiscard]] const core::TypeDescriptor& getType() const noexcept {
        return *type;
    }

    // The properties that the kind declares itself, without those that every kind shares.
    [[nodiscard]] const std::deque<Property>& getProperties() const noexcept {
        return properties;
    }

    // The parts of the kind that a style names, such as the `track` and the `knob` of a slider, those of the base first.
    [[nodiscard]] std::span<const std::string> getParts() const noexcept {
        return parts;
    }

    // The states that the kind adds to those of every node.
    [[nodiscard]] std::span<const std::string> getStates() const noexcept {
        return states;
    }

    // The parts that the kind adds to those of the base.
    [[nodiscard]] std::span<const std::string> getOwnParts() const noexcept;

    // Whether the kind adds these parts, states and style properties, each a color or a number as here, so its nodes keep their styles under a kind that declares them.
    [[nodiscard]] bool declares(std::span<const std::string> ownParts, std::span<const std::string> ownStates, std::span<const StyleProperty> ownProperties) const noexcept;

    // The number that `ComponentRegistry::getReload` had when a hot reload changed the kind last, or 0 for a kind that none changed.
    [[nodiscard]] std::uint64_t getReload() const noexcept {
        return reload;
    }

    // The values of the style that the kind declares for itself, such as the color of the needle of a gauge, which its styles set under `properties` for the node and for each part.
    [[nodiscard]] std::span<const StyleProperty> getStyleProperties() const noexcept {
        return styleProperties;
    }

    // Returns the place of a style property of the kind in `getStyleProperties`, or none.
    [[nodiscard]] std::optional<std::size_t> findStyleProperty(std::string_view propertyName) const noexcept;

    // Throws `std::invalid_argument` for a style property without a name of letters and digits that starts with a lowercase letter, for a name that two style properties share and for a name of a part of the kind.
    void checkStyleProperties() const;

    // The style that a kind added while the app runs gives its nodes over the defaults of every node, and the styles of its variants, which apply in that order under the component styles of the theme.
    [[nodiscard]] const Theme::KindStyles& getStyles() const noexcept {
        return styles;
    }

    // The events the kind reports, each a type of the category `event` in the type registry.
    [[nodiscard]] std::span<const core::TypeDescriptor* const> getEvents() const noexcept {
        return events;
    }

    // The names that handlers hear the events by, such as `click`, in the order of `getEvents`.
    [[nodiscard]] std::span<const std::string_view> getEventNames() const noexcept {
        return eventNames;
    }

    // The names of the events that a kind added while the app runs names in its description, which its nodes report with `Component::emit`, each a `KindEvent`.
    [[nodiscard]] std::span<const std::string> getNamedEvents() const noexcept {
        return namedEvents;
    }

    // Whether the nodes of the kind report an event of the name, one of the kind or one that every kind shares.
    [[nodiscard]] bool hasEvent(std::string_view event) const noexcept;

    // What the nodes of the kind read from the theme, which they write while they draw, so it changes through a description that is otherwise fixed.
    [[nodiscard]] ThemeUse& getThemeUse() const noexcept {
        return *themeUse;
    }

    // Finds a property of the kind or of every kind, or returns null.
    [[nodiscard]] const Property* findProperty(std::string_view propertyName) const noexcept;

    // Reads every property that the values of the reader hold into the node, those of every kind first.
    void read(PropertyReader& reader, Component& component) const;

    // Writes the current value of every property of the node.
    [[nodiscard]] core::Json write(const Component& component) const;

    // Writes the current value of every property that is not read-only, which reads back into the same node.
    [[nodiscard]] core::Json writeSettings(const Component& component) const;

    // Writes the properties that the person changes by using the node, such as the `checked` of a toggle.
    void writePlayerValues(const Component& component, core::Json& values) const;

  private:
    template <typename Kind> friend class KindBuilder;
    friend class ComponentRegistry;

    // Takes the events that a kind added while the app runs names, each of the type of `KindEvent`. Throws `std::invalid_argument` for a name that is not letters and digits starting with a lowercase letter, for one given twice and for one of an event that every node reports.
    void nameEvents(std::vector<std::string> names, const core::TypeDescriptor& eventType);

    // Marks the properties that the person changes by using the node, as `Options::player` describes. Throws `std::invalid_argument` for a name that the kind has no property of and for a read-only property.
    void markPlayerProperties(std::span<const std::string> names);

    // Takes the events and the marks of the person from the description of the same kind that a hot reload adds again, whose properties are those of the same type.
    void takeEvents(KindDescriptor& fresh);

    // Whether a name is letters and digits that start with a lowercase letter, as the names of a kind are.
    [[nodiscard]] static bool isPlainName(std::string_view value) noexcept;

    std::string name;
    std::string fullName;
    bool covered = false;
    const KindDescriptor* base;
    const core::TypeDescriptor* type = nullptr;

    // A deque keeps the place of each property while the description grows, since the type registry refers to the properties it holds.
    std::deque<Property> properties;
    std::vector<std::string> parts;
    std::vector<std::string> states;
    std::vector<StyleProperty> styleProperties;
    Theme::KindStyles styles;
    std::vector<const core::TypeDescriptor*> events;
    std::vector<std::string_view> eventNames;
    std::vector<std::string> namedEvents;
    std::unique_ptr<ThemeUse> themeUse = std::make_unique<ThemeUse>();
    std::uint64_t reload = 0;
};

} // namespace haylen::ui
