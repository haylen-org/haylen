// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `5acbd691289726ade90bbbd06837200473fc08c2b19604b7d42d7c623ce5ce58`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Models3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Models3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DModels3D final : public haylen::graphics3d::Models3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics3d::Models3DClient::Options& options)> create;
        std::function<void(varn_dataview* encoded, const haylen::graphics3d::Models3DClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded)> decode;
        std::function<haylen::graphics3d::Models3DClient::Description(HaylenHandle model)> describe;
        std::function<HaylenHandle(HaylenHandle model, std::uint32_t mesh, HaylenOwner owner)> getMesh;
        std::function<HaylenHandle(HaylenHandle model, std::uint32_t material, HaylenOwner owner)> getMaterial;
        std::function<std::uint32_t(HaylenHandle model, std::string_view name)> findMaterial;
        std::function<std::uint64_t(HaylenHandle model, std::uint64_t tree, std::uint64_t parent)> instantiate;
        std::function<HaylenInstance(HaylenHandle model)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle model)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics3d::Models3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void decode(varn_dataview* encoded, const haylen::graphics3d::Models3DClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            answers.decode(encoded, options, owner, decoded);
            return;
        }
        haylen::core::ContractCallback(decoded).release();
    }

    [[nodiscard]] haylen::graphics3d::Models3DClient::Description describe(HaylenHandle model) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(model);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle model, std::uint32_t mesh, HaylenOwner owner) override {
        calls.emplace_back("getMesh");
        if (answers.getMesh) {
            return answers.getMesh(model, mesh, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getMaterial(HaylenHandle model, std::uint32_t material, HaylenOwner owner) override {
        calls.emplace_back("getMaterial");
        if (answers.getMaterial) {
            return answers.getMaterial(model, material, owner);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t findMaterial(HaylenHandle model, std::string_view name) override {
        calls.emplace_back("findMaterial");
        if (answers.findMaterial) {
            return answers.findMaterial(model, name);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t instantiate(HaylenHandle model, std::uint64_t tree, std::uint64_t parent) override {
        calls.emplace_back("instantiate");
        if (answers.instantiate) {
            return answers.instantiate(model, tree, parent);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle model) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(model);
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

    void release(HaylenHandle model) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(model);
        }
    }
};

} // namespace haylen::test
