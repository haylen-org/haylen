// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `edb3abfc2ac8ad4b6c57c581b8230ef1ac65d808c73e894a7b66d5cc65436393`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/assets/TypesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.assets.Types`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAssetsTypes final : public haylen::assets::TypesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::assets::TypeClient type, HaylenOwner owner)> add;
        std::function<HaylenHandle(haylen::assets::TypeClient type, HaylenOwner owner)> replace;
        std::function<HaylenHandle(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner)> addExtensions;
        std::function<HaylenHandle(std::string_view type, std::span<const HaylenString> extensions, haylen::assets::ConverterClient converter, HaylenOwner owner)> addConverter;
        std::function<void(HaylenHandle type)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::assets::TypeClient type, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(type, owner);
        }
        return {};
    }

    HaylenHandle replace(haylen::assets::TypeClient type, HaylenOwner owner) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            return answers.replace(type, owner);
        }
        return {};
    }

    HaylenHandle addExtensions(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner) override {
        calls.emplace_back("addExtensions");
        if (answers.addExtensions) {
            return answers.addExtensions(type, extensions, owner);
        }
        return {};
    }

    HaylenHandle addConverter(std::string_view type, std::span<const HaylenString> extensions, haylen::assets::ConverterClient converter, HaylenOwner owner) override {
        calls.emplace_back("addConverter");
        if (answers.addConverter) {
            return answers.addConverter(type, extensions, converter, owner);
        }
        return {};
    }

    void remove(HaylenHandle type) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(type);
        }
    }
};

} // namespace haylen::test
