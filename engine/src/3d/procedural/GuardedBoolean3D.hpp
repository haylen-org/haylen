#pragma once

#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/3d/procedural/Boolean3DProvider.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::procedural3d {

// The boolean of a plugin as the engine hands it out, whose jobs keep the client of it, so a call that comes after the plugin took its boolean out fails with a sentence and never reaches the plugin.
class GuardedBoolean3D final : public Boolean3DProvider {
  public:
    explicit GuardedBoolean3D(Boolean3DClient boolean) : client(boolean) {}

    void combine(const Boolean3DClient::Solid& first, const Boolean3DClient::Solid& second, Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) override;

    // Refuses every later call and returns once the calls that run ended.
    void close() noexcept {
        calls.close();
    }

  private:
    Boolean3DClient client;
    core::PluginCalls calls{"The boolean of meshes of a plugin"};
};

} // namespace haylen::procedural3d
