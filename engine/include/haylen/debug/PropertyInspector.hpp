#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/Inspector.hpp"

namespace haylen::debug {

// Lists and edits the properties that a registered type marks with `inspect` as entries of the inspector, for every root that shows objects of registered types, such as the objects that native code watches and the worlds of 3D.
class PropertyInspector final {
  public:
    using Reader = core::FunctionRef<core::Variant(const core::TypeDescriptor::Property& property)>;

    // Adds an entry for each inspected property of the type and of its bases, sorted by name, with the value that `read` gives it, until the listing is full. Listing the same type again allocates nothing.
    void list(const core::TypeDescriptor& type, Reader read, Inspector::Writer& entries);

    // Returns the inspected property of the name. Throws `std::invalid_argument` for a name that the type does not show.
    [[nodiscard]] static const core::TypeDescriptor::Property& find(const core::TypeDescriptor& type, std::string_view name);

    // Reads the text of an edit as the kind of the property: `true` or `false`, a whole number, a number, the numbers of a vector or a rotation such as `(1, 2.5, 3)`, the four channels of a color or its form `#AARRGGBB`, the name of a value of an enum or the text itself. Throws `std::invalid_argument` for a property that the inspector does not edit and for a text that is no value of its kind.
    [[nodiscard]] static core::Variant read(const core::TypeDescriptor::Property& property, std::string_view text);

    // Appends the text of a value, such as `(1, 2.5, 3)`, which allocates nothing while the text has room.
    static void appendValue(std::string& output, const core::Variant& value);

    // Whether the inspector edits the property, which its type lets it write and whose kind reads from text.
    [[nodiscard]] static bool isEditable(const core::TypeDescriptor::Property& property) noexcept;

  private:
    [[nodiscard]] static std::string_view getTypeName(const core::TypeDescriptor::Property& property) noexcept;
    static void describeMetadata(const core::TypeDescriptor::Property& property, Inspector::Metadata& metadata);
    static void describeValue(const core::TypeDescriptor::Property& property, const core::Variant& value, std::string& text);
    [[nodiscard]] static core::Variant readVector(const core::TypeDescriptor::Property& property, std::string_view text);

    // The properties of the listing in progress, which keeps its storage between listings.
    std::vector<const core::TypeDescriptor::Property*> listed;
};

} // namespace haylen::debug
