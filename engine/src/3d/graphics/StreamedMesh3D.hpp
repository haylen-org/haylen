#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/MeshStream3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/graphics/StreamedResource.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

// A mesh of a model that streams its levels of detail. The mesh made of its lowest level stays on the GPU next to a finer one, so the mesh gives a finer level back at once.
class StreamedMesh3D final : public graphics::StreamedResource {
  public:
    // Makes a mesh of the lowest level of the stream stream the finer ones, for as long as a handle of the mesh lives.
    StreamedMesh3D(const Mesh3D& target, std::shared_ptr<const MeshStream3D> source);

    [[nodiscard]] Kind getKind() const noexcept override {
        return Kind::Mesh;
    }
    [[nodiscard]] std::string_view getFile() const noexcept override {
        return stream->getFile();
    }
    [[nodiscard]] std::span<const Start> getStarts() const noexcept override {
        return starts;
    }
    [[nodiscard]] std::shared_ptr<const void> hold() const noexcept override {
        return mesh.lock();
    }

    [[nodiscard]] std::optional<std::size_t> takeRequest(std::size_t wanted) noexcept override;
    [[nodiscard]] std::unique_ptr<Load> makeLoad(std::size_t start) const override;
    void show(graphics::Device& device, std::size_t start, Load& load) override;
    void showSmallest(graphics::Device& device) override;
    [[nodiscard]] bool restore(graphics::Device& device) override;

  private:
    // The vertices of a level and of those below it.
    class Levels final : public Load {
      public:
        Levels(std::shared_ptr<const MeshStream3D> source, std::size_t first) noexcept : stream(std::move(source)), level(first) {}

        void read() override {
            document = stream->read(level);
        }
        [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept override {
            return stream->isWaiting(offset);
        }
        void decode() override {
            mesh = stream->decode(document, level);
            document = {};
        }

        [[nodiscard]] const ModelData3D::Mesh& getMesh() const noexcept {
            return mesh;
        }

      private:
        std::shared_ptr<const MeshStream3D> stream;
        std::size_t level = 0;
        gltf::GltfDocument3D document;
        ModelData3D::Mesh mesh;
    };

    [[nodiscard]] std::size_t getSmallest() const noexcept {
        return starts.size() - 1;
    }

    std::weak_ptr<Mesh3D::State> mesh;
    std::shared_ptr<const MeshStream3D> stream;

    // The box that the mesh streams with, which grows with each level that reaches past it, unless the app gave the mesh a box of its own.
    math::Box3D box;

    // The starts of the stream, whose bytes become exact as each one shows.
    std::vector<Start> starts;

    // The mesh of the lowest level while the mesh holds a finer one, or an invalid handle.
    Mesh3D lowest;
};

} // namespace haylen::graphics3d
