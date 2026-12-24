#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/animation/ModifierKinds.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation3d {

// The kinds of skeleton modifiers by name, each a function that makes a modifier from a description, such as `{"kind": "twoBone", "upper": "thigh", "middle": "shin", "end": "foot"}`, which the 3D animation plugin keeps with its built-in kinds and which plugins and scripts extend, so a description names any kind the same way.
class SkeletonModifiers3D final {
  public:
    // Makes a modifier from the description, whose `kind` the registry already read. Throws `std::invalid_argument` for a description that the kind does not take, through the reader, which names the key.
    using Factory = std::function<std::shared_ptr<SkeletonModifier3D>(const core::JsonReader& description)>;

    // Adds a kind under a name, until the connection or its owner ends. Throws `std::invalid_argument` for an empty name, a name that a kind holds already and no function.
    core::Connection add(std::string name, Factory factory, core::Lifetime owner = {});

    // Makes a modifier of the kind that the `kind` of the description names. Throws `std::invalid_argument` with a sentence that names the kinds for a kind that nothing added, and as the kind throws.
    [[nodiscard]] std::shared_ptr<SkeletonModifier3D> make(const core::JsonReader& description) const;

    [[nodiscard]] bool has(std::string_view name) const;

    // The names of the kinds in the order of their names.
    [[nodiscard]] std::vector<std::string> getKinds() const;

  private:
    animation::ModifierKinds kinds;
};

} // namespace haylen::animation3d
