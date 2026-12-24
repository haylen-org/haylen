// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `68770846a0c82eeee2a0c36b77454d2d0d60e305750696588477e6e320f67122`.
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

    HaylenHandle add(std::string_view plugin, std::string_view view, haylen::platform::NativeViewMakerClient maker, HaylenOwner owner) override {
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
