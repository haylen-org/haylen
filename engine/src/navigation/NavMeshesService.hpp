#pragma once

#include <cstdint>
#include <format>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::navigation {

// What the providers of the navigation meshes of both dimensions do alike: they lend a plugin the mesh and the crowd that somebody hands it as an object of a registered type, such as an asset or the argument of a method that a script calls. The types of the dimension are its `Provider`, its `NavMesh` and its `Crowd` with their clients, and the `LentNavMesh` and `LentCrowd` that share them with a plugin.
template <typename Types> class NavMeshesService : public Types::Provider {
  public:
    using NavMesh = typename Types::NavMesh;
    using Crowd = typename Types::Crowd;

    // Registers the types of the meshes and the crowds and takes the engine, on whose job system the lent ones work, once the plugin starts.
    void start(core::Engine& owner) {
        engine = &owner;
        meshType = owner.getTypes().template add<NavMesh>().getId();
        crowdType = owner.getTypes().template add<Crowd>().getId();
    }

    [[nodiscard]] typename Types::NavMeshClient fromInstance(HaylenInstance instance) override {
        return lend(require<NavMesh>(instance, meshType, "navigation mesh"));
    }

    [[nodiscard]] typename Types::CrowdClient crowdFromInstance(HaylenInstance instance) override {
        return lend(require<Crowd>(instance, crowdType, "crowd"));
    }

  protected:
    // Shares the mesh or the crowd with a plugin until the plugin releases the object.
    [[nodiscard]] typename Types::NavMeshClient lend(NavMesh& mesh) const {
        return Types::LentNavMesh::lend(mesh.shared_from_this(), &engine->getJobs());
    }

    [[nodiscard]] typename Types::CrowdClient lend(Crowd& crowd) const {
        return Types::LentCrowd::lend(crowd.shared_from_this(), &engine->getJobs());
    }

    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }

  private:
    template <typename Shared> [[nodiscard]] Shared& require(HaylenInstance instance, std::uint32_t type, std::string_view what) const {
        if (instance.pointer == nullptr || instance.type != type) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no {}. Pass an object of the registered type \"{}\".", what, engine->getTypes().at(type).getName()));
        }

        return *static_cast<Shared*>(instance.pointer);
    }

    core::Engine* engine = nullptr;
    std::uint32_t meshType = 0;
    std::uint32_t crowdType = 0;
};

} // namespace haylen::navigation
