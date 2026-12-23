#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// The editors that tools, such as the inspector, show a value with, chosen by the name of its property or by the type of its value. An editor is the template of a cell, a tree of nodes whose properties bind fields of the item, with how it writes a value into those fields and how it reads the value back from a field the person changed. The engine gives an editor to every kind of value of the type registry and to every value of a style, and plugins and apps add editors for their own properties and types, which take precedence over the editors added before them.
class PropertyEditors final {
  public:
    // What an editor shows: the name of the property, the type of its value, whether the person may change it, and the range, the unit and the choices of the property. A type is a kind of value, such as `number` or `color`, `choice` for an enum, a value of a style, such as `paint`, or a type that a plugin names. The property is the property of the type registry that the value belongs to, or null for a value that a tool describes itself, such as a value of a style.
    struct Field {
        std::string_view name{};
        std::string_view type{};
        bool readOnly = false;
        std::optional<core::TypeDescriptor::Range> range{};
        std::string_view unit{};
        std::span<const std::string> choices{};
        const core::TypeDescriptor::Property* property = nullptr;
    };

    // Writes the fields that the template binds for a value, such as `value`, `min` and `max` of a number field.
    using Show = std::function<void(const Field& field, const core::Variant& value, core::Json& fields)>;

    // Returns the value that a change of one field of the template makes of the current value, or throws `std::invalid_argument` with a sentence for a change that makes no value, such as text that is no number.
    using Read = std::function<core::Variant(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value)>;

    // Whether the editor shows a value, so an editor that cannot show one form of a value, such as a border with sides of their own, lets the next editor show it.
    using Accepts = std::function<bool(const Field& field, const core::Variant& value)>;

    struct Editor {
        core::Json cell;
        Show show;
        Read read;
        Accepts accepts;
    };

    // What an editor edits: the values of a type, or the values of the properties of a name whatever their type, such as `background`.
    struct Match {
        std::string type;
        std::string property;
    };

    // An editor that a lookup found, with the name of the type of cell that its template makes, which no other editor shares.
    // It lasts while the lookup is held, so an editor that removes itself while it shows or reads a value finishes.
    struct Found {
        std::string_view cellType;
        std::shared_ptr<const Editor> editor;
    };

    // The types of the kinds of values, of the enums, of the values of styles, and the type of the editor of every value, which shows any value as JSON text.
    static constexpr std::string_view kChoice = "choice";
    static constexpr std::string_view kPaint = "paint";
    static constexpr std::string_view kEdges = "edges";
    static constexpr std::string_view kCorners = "corners";
    static constexpr std::string_view kShadow = "shadow";
    static constexpr std::string_view kBorder = "border";
    static constexpr std::string_view kText = "text";

    // The fields of the row of a tool around an editor, which no editor binds.
    static constexpr std::array<std::string_view, 5> kRowFields{"label", "hint", "unit", "hasUnit", "editable"};

    PropertyEditors();
    ~PropertyEditors();

    PropertyEditors(const PropertyEditors&) = delete;
    PropertyEditors& operator=(const PropertyEditors&) = delete;

    // Adds an editor until its owner ends or its connection disconnects. Throws `std::invalid_argument` for a match that names both a type and a property or neither, an editor without a template, `show` or `read`, or a template that binds a field of the row.
    core::Connection add(Match match, Editor editor, core::Lifetime owner);

    // Takes every editor out, with the functions of plugins and scripts that they hold, once no tool shows a value any more.
    void clear() noexcept;

    // Finds the editor of a value: the newest editor of the name of its property that accepts it, then the newest editor of its type that accepts it, and the editor of JSON text, which takes every value.
    [[nodiscard]] Found find(const Field& field, const core::Variant& value) const;

    // Returns the type of a kind of value, such as `number` for a number, and `choice` for an enum.
    [[nodiscard]] static std::string_view getType(const core::TypeDescriptor::Property& property) noexcept;

    // Grows with every editor that comes or goes, so a tool that built the types of its cells from the editors knows to build them again.
    [[nodiscard]] std::uint64_t getRevision() const noexcept;

    // Calls a function with the name of the type of cell and the template of every editor that lasts, such as to build the types of a collection.
    void forEach(const std::function<void(std::string_view cellType, const core::Json& cell)>& visit) const;

  private:
    class Entry;
    class FindScope;

    void remove(const Entry& entry) noexcept;
    void prune() noexcept;
    static void check(const Match& match, const Editor& editor);
    static void checkFields(const core::Json& node);
    [[nodiscard]] static bool accepts(const Entry& entry, const Field& field, const core::Variant& value);

    std::vector<std::shared_ptr<Entry>> entries;
    std::uint64_t serial = 0;
    mutable std::uint64_t revision = 0;

    // Lookups run the `accepts` of editors, which may add or remove editors, so entries leave the list only while no lookup runs.
    mutable int finding = 0;
};

} // namespace haylen::ui
