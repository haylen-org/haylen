#pragma once

#include <span>
#include <string_view>

#include "haylen/3d/graphics/Parameters3DProvider.hpp"

namespace haylen::graphics3d {

class Renderer3D;

// The provider of `haylen.graphics3d.Parameters3D`, which hands the parameters of plugins to the scene of the 3D renderer.
class Parameters3DService final : public Parameters3DProvider {
  public:
    explicit Parameters3DService(Renderer3D& target) noexcept : renderer(target) {}

    void set(std::string_view collection, std::string_view uniform, std::span<const float> values) override;
    bool remove(std::string_view collection) noexcept override;

  private:
    Renderer3D& renderer;
};

} // namespace haylen::graphics3d
