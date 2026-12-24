#pragma once

#include <cstdint>
#include <format>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::navigation {

// What the providers of the navigation meshes of both dimensions do alike: they lend a plugin the mesh and the crowd that somebody hands it as an object of a registered type, such as an asset or the argument of a method that a script calls, and answer the object of a mesh and a crowd that the plugin made. The types of the dimension are its `Plugin`, its `Provider`, its `NavMesh` and its `Crowd` with their clients, the `LentNavMesh` and `LentCrowd` that share them with a plugin, and the `ContractNavMesh` that reaches a mesh of a backend of a plugin.
template <typename Types> class NavMeshesService : public Types::Provider {
  public:
    using NavMesh = typename Types::NavMesh;
    using NavMeshClient = typename Types::NavMeshClient;
    using Crowd = typename Types::Crowd;
    using CrowdClient = typename Types::CrowdClient;

    // The plugin of the dimension outlives the service, which it holds.
    explicit NavMeshesService(typename Types::Plugin& owner) noexcept : plugin(owner) {}

    // Registers the types of the meshes and the crowds and takes the engine, on whose job system the lent ones work, once the plugin starts.
    void start(core::Engine& owner) {
        engine = &owner;
        meshType = owner.getTypes().template add<NavMesh>().getId();
        crowdType = owner.getTypes().template add<Crowd>().getId();
    }

    [[nodiscard]] NavMeshClient fromInstance(HaylenInstance instance) override {
        return lend(require<NavMesh>(instance, meshType, "navigation mesh"));
    }

    [[nodiscard]] CrowdClient crowdFromInstance(HaylenInstance instance) override {
        return lend(require<Crowd>(instance, crowdType, "crowd"));
    }

    // The plugin of the dimension follows what it hands out, so the tiles of the mesh rebuild and its debug drawing shows it, whoever holds it.
    [[nodiscard]] HaylenInstance getInstance(NavMeshClient mesh) override {
        const std::shared_ptr<NavMesh> shared = require(mesh);
        plugin.track(shared);
        return {.type = meshType, .pointer = shared.get()};
    }

    [[nodiscard]] HaylenInstance getCrowdInstance(CrowdClient crowd) override {
        const std::shared_ptr<Crowd> shared = Types::LentCrowd::find(crowd);
        if (!shared) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The object is no crowd of the engine. Make the crowd with \"createCrowd\" of the mesh that \"fromBackend\" returns.");
        }

        plugin.track(shared);
        return {.type = crowdType, .pointer = shared.get()};
    }

    // The plugin says what a mesh of its own offers, as its backend does for the meshes that the engine asks it for.
    [[nodiscard]] NavMeshClient fromBackend(NavMeshClient mesh, const typename Types::Capabilities& capabilities) override {
        if (const std::shared_ptr<NavMesh> known = Types::LentNavMesh::find(mesh)) {
            plugin.track(known);
            return mesh;
        }

        if (const auto mismatch = mesh.findMismatch(capabilities)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, core::ContractCapabilities::describe(kOwnMesh, "table", *mismatch));
        }

        const auto made = std::make_shared<NavMesh>(std::make_unique<typename Types::ContractNavMesh>(mesh, capabilities, kOwnMesh));
        plugin.track(made);
        return lend(*made);
    }

  protected:
    // Shares the mesh or the crowd with a plugin until the plugin releases the object.
    [[nodiscard]] NavMeshClient lend(NavMesh& mesh) const {
        return Types::LentNavMesh::lend(mesh.shared_from_this(), &engine->getJobs());
    }

    [[nodiscard]] CrowdClient lend(Crowd& crowd) const {
        return Types::LentCrowd::lend(crowd.shared_from_this(), &engine->getJobs());
    }

    // Returns the mesh of the engine behind an object of a plugin.
    [[nodiscard]] std::shared_ptr<NavMesh> require(NavMeshClient mesh) const {
        std::shared_ptr<NavMesh> shared = Types::LentNavMesh::find(mesh);
        if (!shared) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The object is no navigation mesh of the engine. Pass a mesh that a backend of a plugin made to \"fromBackend\" first.");
        }

        return shared;
    }

    [[nodiscard]] typename Types::Plugin& getPlugin() const noexcept {
        return plugin;
    }

    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }

  private:
    // How the sentences about a mesh that a plugin brings without a backend name it.
    static constexpr std::string_view kOwnMesh = "navigation mesh of the plugin";

    template <typename Shared> [[nodiscard]] Shared& require(HaylenInstance instance, std::uint32_t type, std::string_view what) const {
        if (instance.pointer == nullptr || instance.type != type) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no {}. Pass an object of the registered type \"{}\".", what, engine->getTypes().at(type).getName()));
        }

        return *static_cast<Shared*>(instance.pointer);
    }

    typename Types::Plugin& plugin;
    core::Engine* engine = nullptr;
    std::uint32_t meshType = 0;
    std::uint32_t crowdType = 0;
};

} // namespace haylen::navigation
