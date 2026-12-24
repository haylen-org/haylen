#pragma once

#include <memory>

#include "haylen/3d/gltf/DracoEncoder3D.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::gltf {

// The built-in plugin `haylen.gltf.draco`, which provides the encoder of Draco to the export of 3D models. It is off until the `engine.add` of `haylen.json` names it, so an app that never writes such files leaves the encoder out of its binary, while the reader of glTF files decodes them in every app.
class Draco3DPlugin final : public core::Plugin {
  public:
    Draco3DPlugin();
    ~Draco3DPlugin() override;

    void define(core::PluginDefinition& definition) override;

  private:
    std::unique_ptr<DracoEncoder3D> encoder;
};

} // namespace haylen::gltf
