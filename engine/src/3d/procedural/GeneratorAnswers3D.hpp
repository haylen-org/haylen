#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// The lists of the plugin contract that the answers of `haylen.procedural3d.Generators3D` lend to a callback. A job fills them, so the frame thread copies no vertex, and every view lasts as long as its owner.
class GeneratorAnswers3D final {
  public:
    class Mesh final {
      public:
        Mesh() = default;
        explicit Mesh(Geometry3D&& geometry);

        [[nodiscard]] Generators3DClient::Geometry view() const noexcept;

      private:
        std::vector<HaylenVec3> positions{};
        std::vector<HaylenVec3> normals{};
        std::vector<HaylenVec2> uvs{};
        std::vector<HaylenColor> colors{};
        std::vector<std::uint32_t> indices{};
        std::vector<HaylenProcedural3DGenerators3DGroup> groups{};
    };

    // The streets, the blocks and the lots point into the corners, so a city moves and never copies.
    class City final {
      public:
        City(const CityLayout3D& layout, Mesh&& mesh);
        City(City&&) noexcept = default;
        City& operator=(City&&) noexcept = default;
        City(const City&) = delete;
        City& operator=(const City&) = delete;
        ~City() = default;

        [[nodiscard]] Generators3DClient::Planned view() const noexcept;

      private:
        [[nodiscard]] static std::size_t countCorners(const CityLayout3D& layout) noexcept;
        [[nodiscard]] std::span<const HaylenVec2> addOutline(std::span<const math::Vec2> outline);

        std::vector<HaylenVec2> corners{};
        std::vector<HaylenProcedural3DGenerators3DCityStreet> streets{};
        std::vector<HaylenProcedural3DGenerators3DCityBlock> blocks{};
        std::vector<HaylenProcedural3DGenerators3DCityLot> lots{};
        Mesh ground;
    };

    class Wood final {
      public:
        explicit Wood(const TreeSkeleton3D& tree);

        [[nodiscard]] Generators3DClient::Tree view() const noexcept;

      private:
        std::vector<HaylenProcedural3DGenerators3DTreeNode> nodes{};
        std::vector<HaylenProcedural3DGenerators3DTreeLeaf> leaves{};
    };

    // The samples of a field with the box around what its edits changed, or nothing for edits that changed none.
    class Samples final {
      public:
        Samples(const DistanceField3D& field, const std::optional<math::Box3D>& changes);

        [[nodiscard]] Generators3DClient::Edited view() const noexcept;

      private:
        std::vector<float> values{};
        std::vector<HaylenColor> colors{};
        std::optional<math::Box3D> bounds{};
    };

    GeneratorAnswers3D() = delete;

  private:
    // The values of a list in the types of the contract.
    template <typename Target, typename Value> [[nodiscard]] static std::vector<Target> toList(std::span<const Value> values);
};

} // namespace haylen::procedural3d
