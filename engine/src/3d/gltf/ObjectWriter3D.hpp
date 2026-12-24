#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::gltf {

// Writes what every object of a glTF file shares, its values without those that hold their default, its name, its extras and its extensions, and keeps the names of the extensions that the objects carry, which the file has to list.
class ObjectWriter3D final {
  public:
    // The shortest decimal number that reads back as the same float.
    [[nodiscard]] static core::Json number(float value);
    [[nodiscard]] static core::Json numbers(std::span<const float> values);
    [[nodiscard]] static core::Json numbers(math::Vec2 value);
    [[nodiscard]] static core::Json numbers(math::Vec3 value);
    [[nodiscard]] static core::Json numbers(math::Vec4 value);
    [[nodiscard]] static core::Json numbers(const math::Quat& value);

    // Sets a value, or takes the key out when the value is the default that a reader takes without the key.
    static void set(core::Json& object, std::string_view key, core::Json value, const core::Json& fallback);

    // Sets the index of another object, or takes the key out when the object names none.
    static void setIndex(core::Json& object, std::string_view key, const std::optional<std::size_t>& index);
    static void setIndices(core::Json& object, std::string_view key, const std::vector<std::size_t>& indices);
    static void setName(core::Json& object, const std::string& name);

    // The extensions of an object as the file gave them, or an empty object.
    [[nodiscard]] static core::Json copyExtensions(const core::Json& extensions);

    // The data of an extension that the document holds in fields of its own, which keeps the keys that the document does not know. An object that no longer uses the extension loses it and gets null.
    [[nodiscard]] static core::Json* open(core::Json& extensions, std::string_view name, bool used);

    // Gives an object its extensions and its extras, and lists the names of its extensions.
    void finish(core::Json& object, core::Json extensions, const core::Json& extras);
    void addExtension(std::string_view name);

    [[nodiscard]] const std::set<std::string, std::less<>>& getExtensions() const noexcept {
        return names;
    }

  private:
    // Lists the extensions of the objects inside the data of an extension, such as the transform of a texture of a material layer.
    void collect(const core::Json& value);

    std::set<std::string, std::less<>> names;
};

} // namespace haylen::gltf
