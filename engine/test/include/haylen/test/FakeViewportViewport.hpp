// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `1e45907bc66c577357252e4d09639e1215e0976a851df0e4e3fdd729f7cd35d6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/viewport/ViewportProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.viewport.Viewport`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeViewportViewport final : public haylen::viewport::ViewportProvider {
  public:
    struct Answers {
        std::function<haylen::viewport::ViewportClient::Mapping()> getMapping;
        std::function<void(haylen::viewport::ScalingPolicy scaling)> setScaling;
        std::function<void(haylen::math::Vec2 size)> setDesignSize;
        std::function<haylen::math::Vec2(haylen::math::Vec2 point)> toDesign;
        std::function<haylen::math::Vec2(haylen::math::Vec2 point)> toFramebuffer;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::viewport::ViewportClient::Mapping getMapping() noexcept override {
        calls.emplace_back("getMapping");
        if (answers.getMapping) {
            return answers.getMapping();
        }
        return {};
    }

    void setScaling(haylen::viewport::ScalingPolicy scaling) noexcept override {
        calls.emplace_back("setScaling");
        if (answers.setScaling) {
            answers.setScaling(scaling);
        }
    }

    void setDesignSize(haylen::math::Vec2 size) override {
        calls.emplace_back("setDesignSize");
        if (answers.setDesignSize) {
            answers.setDesignSize(size);
        }
    }

    [[nodiscard]] haylen::math::Vec2 toDesign(haylen::math::Vec2 point) noexcept override {
        calls.emplace_back("toDesign");
        if (answers.toDesign) {
            return answers.toDesign(point);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 toFramebuffer(haylen::math::Vec2 point) noexcept override {
        calls.emplace_back("toFramebuffer");
        if (answers.toFramebuffer) {
            return answers.toFramebuffer(point);
        }
        return {};
    }
};

} // namespace haylen::test
