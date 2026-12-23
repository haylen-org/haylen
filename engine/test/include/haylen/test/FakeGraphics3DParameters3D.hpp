// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `c5002c1b2d359580d1d1a49fdf05bca839f55964c1a1cf324da79afc3230b2e0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Parameters3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.Parameters3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DParameters3D final : public haylen::graphics3d::Parameters3DProvider {
  public:
    struct Answers {
        std::function<void(std::string_view collection, std::string_view uniform, std::span<const float> values)> set;
        std::function<bool(std::string_view collection)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void set(std::string_view collection, std::string_view uniform, std::span<const float> values) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(collection, uniform, values);
        }
    }

    [[nodiscard]] bool remove(std::string_view collection) noexcept override {
        calls.emplace_back("remove");
        if (answers.remove) {
            return answers.remove(collection);
        }
        return {};
    }
};

} // namespace haylen::test
