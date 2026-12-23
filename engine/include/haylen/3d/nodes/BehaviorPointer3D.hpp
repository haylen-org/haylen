#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// The template of a pointer into the object model of a glTF file that a node of a behavior graph reads or writes, such as `/nodes/{node}/translation`, whose segments in square brackets take whole numbers and those in curly brackets references from the inputs of the node when it runs.
class BehaviorPointer3D final {
  public:
    struct Parameter {
        std::string id{};
        BehaviorValue3D::Type type = BehaviorValue3D::Type::Int;
    };

    // Throws `std::invalid_argument` with the sentence that says what is wrong with the template.
    explicit BehaviorPointer3D(std::string_view text);

    [[nodiscard]] const std::vector<Parameter>& getParameters() const noexcept {
        return parameters;
    }

    // Writes the pointer that the values of the parameters make into `result`, which keeps its storage. Returns `false` for a negative number and for a reference that is null or that names an object of another collection than the one before it.
    [[nodiscard]] bool write(std::span<const BehaviorValue3D> values, std::string& result) const;

  private:
    void readSegment(std::string_view segment, std::string_view text);
    [[nodiscard]] static std::string readLiteral(std::string_view segment, std::string_view text);
    [[nodiscard]] static std::string readParameter(std::string_view segment, std::string_view text);
    [[noreturn]] static void fail(std::string_view text, std::string_view problem);

    // The text before each parameter and after the last one.
    std::vector<std::string> literals{1};
    std::vector<Parameter> parameters{};
};

} // namespace haylen::nodes3d
