// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `18dafeb7103a457a040e5f5b10f5a9a9e52c45f83993d08ce4b7a3d4751e84e3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/SurfacesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Surfaces`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiSurfaces final : public haylen::ui::SurfacesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::ui::SurfacesClient::Options& options)> create;
        std::function<HaylenHandle(HaylenOwner owner, std::uint32_t output, const haylen::ui::SurfacesClient::OutputOptions& options)> createOnOutput;
        std::function<void(HaylenHandle surface, const haylen::ui::SurfacesClient::Options& options)> reshape;
        std::function<haylen::ui::SurfacesClient::Description(HaylenHandle surface)> describe;
        std::function<HaylenInstance(HaylenHandle surface)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<HaylenHandle(HaylenHandle surface, HaylenOwner owner)> getTarget;
        std::function<void(HaylenHandle surface, HaylenHandle target)> setSharedTarget;
        std::function<void(HaylenHandle surface)> show;
        std::function<void(HaylenHandle surface)> hide;
        std::function<void(HaylenHandle surface)> focus;
        std::function<void(HaylenHandle surface, std::span<const HaylenVec2> corners)> setScreenCorners;
        std::function<bool(HaylenHandle surface, const haylen::ui::LayerClient::Pointer& pointer)> sendPointer;
        std::function<void(HaylenHandle surface)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ui::SurfacesClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle createOnOutput(HaylenOwner owner, std::uint32_t output, const haylen::ui::SurfacesClient::OutputOptions& options) override {
        calls.emplace_back("createOnOutput");
        if (answers.createOnOutput) {
            return answers.createOnOutput(owner, output, options);
        }
        return {};
    }

    void reshape(HaylenHandle surface, const haylen::ui::SurfacesClient::Options& options) override {
        calls.emplace_back("reshape");
        if (answers.reshape) {
            answers.reshape(surface, options);
        }
    }

    [[nodiscard]] haylen::ui::SurfacesClient::Description describe(HaylenHandle surface) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(surface);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle surface) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(surface);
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

    [[nodiscard]] HaylenHandle getTarget(HaylenHandle surface, HaylenOwner owner) override {
        calls.emplace_back("getTarget");
        if (answers.getTarget) {
            return answers.getTarget(surface, owner);
        }
        return {};
    }

    void setSharedTarget(HaylenHandle surface, HaylenHandle target) override {
        calls.emplace_back("setSharedTarget");
        if (answers.setSharedTarget) {
            answers.setSharedTarget(surface, target);
        }
    }

    void show(HaylenHandle surface) override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show(surface);
        }
    }

    void hide(HaylenHandle surface) override {
        calls.emplace_back("hide");
        if (answers.hide) {
            answers.hide(surface);
        }
    }

    void focus(HaylenHandle surface) override {
        calls.emplace_back("focus");
        if (answers.focus) {
            answers.focus(surface);
        }
    }

    void setScreenCorners(HaylenHandle surface, std::span<const HaylenVec2> corners) override {
        calls.emplace_back("setScreenCorners");
        if (answers.setScreenCorners) {
            answers.setScreenCorners(surface, corners);
        }
    }

    [[nodiscard]] bool sendPointer(HaylenHandle surface, const haylen::ui::LayerClient::Pointer& pointer) override {
        calls.emplace_back("sendPointer");
        if (answers.sendPointer) {
            return answers.sendPointer(surface, pointer);
        }
        return {};
    }

    void release(HaylenHandle surface) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(surface);
        }
    }
};

} // namespace haylen::test
