// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `048d5f546defb6a7dc3abe401497e3e6b20b2a8165b5a116bb2fb7f77cc6fb81`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/graphics/TexturesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.Textures`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsTextures final : public haylen::graphics::TexturesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics::TexturesClient::Options& options)> create;
        std::function<void(varn_dataview* encoded, const haylen::graphics::TexturesClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded)> decode;
        std::function<HaylenHandle(HaylenOwner owner, HaylenHandle texture, const haylen::graphics::TexturesClient::ViewOptions& options)> createView;
        std::function<void(HaylenHandle texture, const haylen::graphics::TexturesClient::Update& update)> update;
        std::function<void(HaylenHandle texture, const haylen::graphics::TexturesClient::Image& image)> replace;
        std::function<haylen::graphics::TexturesClient::ImportState(HaylenHandle texture, const haylen::gpu::PlatformFrame& frame, HaylenCallback released)> importImage;
        std::function<haylen::graphics::TexturesClient::Description(HaylenHandle texture)> describe;
        std::function<std::uint64_t(HaylenHandle texture)> getGpuImage;
        std::function<void(HaylenHandle texture, std::string_view label)> setLabel;
        std::function<HaylenInstance(HaylenHandle texture)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle texture)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics::TexturesClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void decode(varn_dataview* encoded, const haylen::graphics::TexturesClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            answers.decode(encoded, options, owner, decoded);
            return;
        }
        haylen::core::ContractCallback(decoded).release();
    }

    [[nodiscard]] HaylenHandle createView(HaylenOwner owner, HaylenHandle texture, const haylen::graphics::TexturesClient::ViewOptions& options) override {
        calls.emplace_back("createView");
        if (answers.createView) {
            return answers.createView(owner, texture, options);
        }
        return {};
    }

    void update(HaylenHandle texture, const haylen::graphics::TexturesClient::Update& update) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(texture, update);
        }
    }

    void replace(HaylenHandle texture, const haylen::graphics::TexturesClient::Image& image) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            answers.replace(texture, image);
        }
    }

    [[nodiscard]] haylen::graphics::TexturesClient::ImportState importImage(HaylenHandle texture, const haylen::gpu::PlatformFrame& frame, HaylenCallback released) override {
        calls.emplace_back("importImage");
        if (answers.importImage) {
            return answers.importImage(texture, frame, released);
        }
        haylen::core::ContractCallback(released).release();
        return {};
    }

    [[nodiscard]] haylen::graphics::TexturesClient::Description describe(HaylenHandle texture) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(texture);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getGpuImage(HaylenHandle texture) override {
        calls.emplace_back("getGpuImage");
        if (answers.getGpuImage) {
            return answers.getGpuImage(texture);
        }
        return {};
    }

    void setLabel(HaylenHandle texture, std::string_view label) override {
        calls.emplace_back("setLabel");
        if (answers.setLabel) {
            answers.setLabel(texture, label);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle texture) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(texture);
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

    void release(HaylenHandle texture) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(texture);
        }
    }
};

} // namespace haylen::test
