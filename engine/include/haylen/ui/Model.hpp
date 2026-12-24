#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::ui {

// The named values that the nodes of GUIs show and change through their `bind`, such as the fields of a settings form. A GUI binds one model with `Gui::setModel` and several GUIs may share one: a bound node takes the value of each field it names before its GUI draws once the field changed, and writes the values that the person changes in it back into those fields as it reports the change.
class Model final {
  public:
    // Takes the fields of an object. Throws `std::invalid_argument` for any other value.
    explicit Model(core::Json fields);

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    [[nodiscard]] const core::Json& getValues() const noexcept {
        return values;
    }

    // The value of a field, or null for a field the model does not hold.
    [[nodiscard]] const core::Json* find(std::string_view field) const;

    // Changes a field and tells the listeners of `changed` at once, which may be while a GUI draws. A value equal to the one the field holds changes nothing, and a null takes the field away, whose nodes keep what they show.
    void set(std::string_view field, core::Json value);

    // The count of the changes of the model, which starts at 1 with the fields it was made with, and the change that changed a field last.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }
    [[nodiscard]] std::uint64_t getRevision(std::string_view field) const;

    // Tells each change of a field with its name and its new value, null for a field that the model holds no more.
    core::Signal<const std::string&, const core::Json&> changed;

  private:
    void remove(std::string_view field);

    core::Json values;
    std::map<std::string, std::uint64_t, std::less<>> revisions;
    std::uint64_t revision = 1;
};

} // namespace haylen::ui
