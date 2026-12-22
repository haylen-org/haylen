// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3042ebd73bb1ad90edad6bd7955a8722a6e64d540987f7e1a4ad28716c0fc9aa`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeViewMakersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.NativeViewMakers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeViewMakers final : public haylen::platform::NativeViewMakersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view plugin, std::string_view view, haylen::platform::NativeViewMakerClient maker, HaylenOwner owner)> add;
        std::function<void(HaylenHandle maker)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view view, haylen::platform::NativeViewMakerClient maker, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(plugin, view, maker, owner);
        }
        return {};
    }

    void remove(HaylenHandle maker) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(maker);
        }
    }
};

} // namespace haylen::test
