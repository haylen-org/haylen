// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `3dc810979e3451fd4fb39f7efb7a1d0655e9c035b4263f36643e7356f4c06a64`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/LayersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Layers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiLayers final : public haylen::ui::LayersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::ui::LayerClient layer, std::int32_t order, HaylenOwner owner)> add;
        std::function<void(HaylenHandle layer)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::ui::LayerClient layer, std::int32_t order, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(layer, order, owner);
        }
        return {};
    }

    void remove(HaylenHandle layer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(layer);
        }
    }
};

} // namespace haylen::test
