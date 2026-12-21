#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace haylen::physics3d {

// A portable state of a 3D world that a world refuses, which is damaged, was made by another version of Haylen or holds other bodies or joints than the world. The world stays as it was, and the rule that the state breaks is a value for the code that checks it, never part of the message.
class PortableStateError3D final : public std::invalid_argument {
  public:
    enum class Problem : std::uint8_t {
        Structure,
        Version,
        Value,
        World,
    };

    explicit PortableStateError3D(Problem rule);

    [[nodiscard]] Problem getProblem() const noexcept {
        return problem;
    }

  private:
    [[nodiscard]] static std::string describe(Problem rule);

    Problem problem;
};

} // namespace haylen::physics3d
