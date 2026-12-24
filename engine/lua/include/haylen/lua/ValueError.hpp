#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace haylen::lua {

// The error of a value that is no argument of the running function, such as a field of a table that a script answers with. Its text is a sentence that names the function and the field, whose path grows as the error leaves the tables that hold it, such as `suggestions[1].kind`.
class ValueError final : public std::runtime_error {
  public:
    // Takes the reason and the name of the running function, empty for one without a name.
    ValueError(std::string_view reason, std::string_view function) : ValueError({}, reason, function) {}

    // The same error of a value in the field, or in the item counted from 1, of a table around it.
    [[nodiscard]] ValueError inField(std::string_view field) const;
    [[nodiscard]] ValueError inItem(std::size_t item) const;

    // The same error of a value that the function returned.
    [[nodiscard]] ValueError inFunction(std::string_view function) const;

    // What is wrong with the value without the name of its field, for a reader that names what holds the value itself.
    [[nodiscard]] const std::string& getReason() const noexcept {
        return cause;
    }

  private:
    ValueError(std::string place, std::string_view reason, std::string_view function);

    [[nodiscard]] static std::string describe(std::string_view place, std::string_view reason, std::string_view function);

    std::string path;
    std::string cause;
    std::string caller;
};

} // namespace haylen::lua
