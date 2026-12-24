// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `9e5ae3531cc16a66817c17791d2b28407f2a038cb03ed6ac193322812a7fb5e0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/RenderTargetsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.RenderTargets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsRenderTargets final : public haylen::graphics::RenderTargetsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics::RenderTargetsClient::Options& options)> create;
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics::RenderTargetsClient::External& images)> importImages;
        std::function<HaylenHandle(HaylenHandle target, std::uint32_t color, HaylenOwner owner)> getTexture;
        std::function<HaylenHandle(HaylenHandle target, HaylenOwner owner)> getDepthTexture;
        std::function<void(HaylenHandle target)> generateMipmaps;
        std::function<haylen::graphics::RenderTargetsClient::Description(HaylenHandle target)> describe;
        std::function<std::uint64_t(HaylenHandle target, std::uint32_t color)> getGpuImage;
        std::function<std::uint64_t(HaylenHandle target, std::uint32_t color)> getColorAttachment;
        std::function<std::uint64_t(HaylenHandle target)> getDepthAttachment;
        std::function<HaylenInstance(HaylenHandle target)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle target)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics::RenderTargetsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle importImages(HaylenOwner owner, const haylen::graphics::RenderTargetsClient::External& images) override {
        calls.emplace_back("importImages");
        if (answers.importImages) {
            return answers.importImages(owner, images);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle target, std::uint32_t color, HaylenOwner owner) override {
        calls.emplace_back("getTexture");
        if (answers.getTexture) {
            return answers.getTexture(target, color, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getDepthTexture(HaylenHandle target, HaylenOwner owner) override {
        calls.emplace_back("getDepthTexture");
        if (answers.getDepthTexture) {
            return answers.getDepthTexture(target, owner);
        }
        return {};
    }

    void generateMipmaps(HaylenHandle target) override {
        calls.emplace_back("generateMipmaps");
        if (answers.generateMipmaps) {
            answers.generateMipmaps(target);
        }
    }

    [[nodiscard]] haylen::graphics::RenderTargetsClient::Description describe(HaylenHandle target) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(target);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getGpuImage(HaylenHandle target, std::uint32_t color) override {
        calls.emplace_back("getGpuImage");
        if (answers.getGpuImage) {
            return answers.getGpuImage(target, color);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getColorAttachment(HaylenHandle target, std::uint32_t color) override {
        calls.emplace_back("getColorAttachment");
        if (answers.getColorAttachment) {
            return answers.getColorAttachment(target, color);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getDepthAttachment(HaylenHandle target) override {
        calls.emplace_back("getDepthAttachment");
        if (answers.getDepthAttachment) {
            return answers.getDepthAttachment(target);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle target) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(target);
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

    void release(HaylenHandle target) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(target);
        }
    }
};

} // namespace haylen::test
