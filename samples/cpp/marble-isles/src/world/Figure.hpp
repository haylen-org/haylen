#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"

namespace marble {

// A model in the world whose named parts move, such as the wheel of a fan. It leaves the world as it ends.
class Figure final {
  public:
    Figure(std::shared_ptr<haylen::graphics3d::RenderWorld3D> owner, const haylen::graphics3d::Model3D& model, const haylen::math::Mat4& where);
    ~Figure();

    Figure(const Figure&) = delete;
    Figure& operator=(const Figure&) = delete;

    void setTransform(const haylen::math::Mat4& value);

    // Turns, moves or stretches a part around its own place in the model.
    void setPart(std::string_view name, const haylen::math::Mat4& change);
    void setTint(std::string_view name, haylen::math::Color color);

  private:
    struct Part {
        std::string name;
        haylen::graphics3d::MeshInstance3D instance;
        haylen::math::Mat4 place;
        haylen::math::Mat4 change;
    };

    [[nodiscard]] Part& find(std::string_view name);
    void show(const Part& part);

    std::shared_ptr<haylen::graphics3d::RenderWorld3D> view;
    haylen::math::Mat4 transform;
    std::vector<Part> parts;
};

} // namespace marble
