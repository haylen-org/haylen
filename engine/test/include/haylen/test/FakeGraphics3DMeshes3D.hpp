// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `d94f7f1ab48a2965dec8a37ea1c2f39f3ab85164b4b88032b93e35f7861b5643`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Meshes3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Meshes3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DMeshes3D final : public haylen::graphics3d::Meshes3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics3d::Meshes3DClient::Options& options)> create;
        std::function<void(HaylenHandle mesh, std::uint32_t firstVertex, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes)> updateVertices;
        std::function<void(HaylenHandle mesh, std::uint32_t firstIndex, haylen::gpu::IndexType indexType, std::span<const std::byte> indices)> updateIndices;
        std::function<void(HaylenHandle mesh, std::uint32_t firstIndex, std::uint32_t indexCount)> setDrawRange;
        std::function<void(HaylenHandle mesh)> clearDrawRange;
        std::function<void(HaylenHandle mesh, haylen::math::Box3D bounds)> setBounds;
        std::function<haylen::graphics3d::Meshes3DClient::Description(HaylenHandle mesh)> describe;
        std::function<HaylenInstance(HaylenHandle mesh)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle mesh)> release;
        std::function<void(std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const haylen::graphics3d::Meshes3DClient::MergeOptions& options, HaylenOwner owner, HaylenCallback merged)> merge;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics3d::Meshes3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void updateVertices(HaylenHandle mesh, std::uint32_t firstVertex, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes) override {
        calls.emplace_back("updateVertices");
        if (answers.updateVertices) {
            answers.updateVertices(mesh, firstVertex, vertexCount, attributes);
        }
    }

    void updateIndices(HaylenHandle mesh, std::uint32_t firstIndex, haylen::gpu::IndexType indexType, std::span<const std::byte> indices) override {
        calls.emplace_back("updateIndices");
        if (answers.updateIndices) {
            answers.updateIndices(mesh, firstIndex, indexType, indices);
        }
    }

    void setDrawRange(HaylenHandle mesh, std::uint32_t firstIndex, std::uint32_t indexCount) override {
        calls.emplace_back("setDrawRange");
        if (answers.setDrawRange) {
            answers.setDrawRange(mesh, firstIndex, indexCount);
        }
    }

    void clearDrawRange(HaylenHandle mesh) override {
        calls.emplace_back("clearDrawRange");
        if (answers.clearDrawRange) {
            answers.clearDrawRange(mesh);
        }
    }

    void setBounds(HaylenHandle mesh, haylen::math::Box3D bounds) override {
        calls.emplace_back("setBounds");
        if (answers.setBounds) {
            answers.setBounds(mesh, bounds);
        }
    }

    [[nodiscard]] haylen::graphics3d::Meshes3DClient::Description describe(HaylenHandle mesh) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(mesh);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle mesh) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(mesh);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle mesh) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(mesh);
        }
    }

    void merge(std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const haylen::graphics3d::Meshes3DClient::MergeOptions& options, HaylenOwner owner, HaylenCallback merged) override {
        calls.emplace_back("merge");
        if (answers.merge) {
            answers.merge(parts, options, owner, merged);
            return;
        }
        haylen::core::ContractCallback(merged).release();
    }
};

} // namespace haylen::test
