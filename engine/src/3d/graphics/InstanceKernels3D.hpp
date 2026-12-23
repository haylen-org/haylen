#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "3d/graphics/InstanceAssembly3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "math/BatchKernels.hpp"

namespace haylen::graphics3d {

// The loops of `InstanceAssembly3D` over four lanes of floats, `math::Float4` for the vector instructions of the build or `math::ScalarFloat4` for one lane at a time, the reference that the vector instructions match.
class InstanceKernels3D final {
  public:
    template <class Lanes> static void writeInstances(const InstanceAssembly3D::Instances& instances, std::span<InstanceRecord3D> records) noexcept {
        for (const std::uint32_t place : instances.places) {
            InstanceRecord3D& record = records[place];
            const math::Color& tint = instances.tints[place];
            const math::Vec4& customData = instances.customData[place];
            writeRows<Lanes>(math::BatchKernels::loadColumns<Lanes>(instances.transforms[place]), record.row0, record.row1, record.row2);
            writeRows<Lanes>(math::BatchKernels::loadColumns<Lanes>(instances.previous[place]), record.previous0, record.previous1, record.previous2);
            record.tint = {tint.r, tint.g, tint.b, tint.a};
            record.customData = {customData.x, customData.y, customData.z, customData.w};
        }
    }

    template <class Lanes> [[nodiscard]] static bool writeCopies(const InstanceAssembly3D::Copies& copies, std::span<InstanceRecord3D> records) noexcept {
        const math::BatchKernels::Columns<Lanes> model = math::BatchKernels::loadColumns<Lanes>(copies.model);
        const auto tint = Lanes::load(std::array{copies.tint.r, copies.tint.g, copies.tint.b, copies.tint.a});
        bool moved = false;
        for (std::size_t copy = 0; copy < copies.transforms.size(); ++copy) {
            const math::BatchKernels::Columns<Lanes> placed = math::BatchKernels::multiplyColumns<Lanes>(model, copies.transforms[copy]);
            const math::BatchKernels::Columns<Lanes> previous = copies.fresh ? placed : math::BatchKernels::loadColumns<Lanes>(copies.placed[copy]);
            math::BatchKernels::storeColumns<Lanes>(placed, copies.placed[copy]);
            if (copies.records[copy] == InstanceAssembly3D::Copies::kHidden) {
                continue;
            }

            InstanceRecord3D& record = records[copies.records[copy]];
            const math::Color own = copies.tints.empty() ? math::Color::white() : copies.tints[copy];
            const math::Vec4& customData = copies.customData.empty() ? copies.instanceData : copies.customData[copy];
            writeRows<Lanes>(placed, record.row0, record.row1, record.row2);
            writeRows<Lanes>(previous, record.previous0, record.previous1, record.previous2);
            Lanes::store(Lanes::multiply(tint, Lanes::load(std::array{own.r, own.g, own.b, own.a})), record.tint);
            record.customData = {customData.x, customData.y, customData.z, customData.w};
            for (std::size_t column = 0; column < placed.size(); ++column) {
                moved = moved || Lanes::anyDifferent(placed[column], previous[column]);
            }
        }

        return moved;
    }

  private:
    // The first three rows of an affine matrix, whose last row is always the same.
    template <class Lanes> static void writeRows(const math::BatchKernels::Columns<Lanes>& columns, std::array<float, 4>& row0, std::array<float, 4>& row1, std::array<float, 4>& row2) noexcept {
        const std::array<typename Lanes::Value, 4> rows = Lanes::transpose(columns);
        Lanes::store(rows[0], row0);
        Lanes::store(rows[1], row1);
        Lanes::store(rows[2], row2);
    }
};

} // namespace haylen::graphics3d
