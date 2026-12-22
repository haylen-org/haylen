// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `5a6df320305a01728cee653996ae63697e8297902794aed3b5d16ffb24ff3e1a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/SettingsSectionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.SettingsSections`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageSettingsSections final : public haylen::storage::SettingsSectionsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view key, haylen::storage::SettingsSectionClient section, HaylenOwner owner)> add;
        std::function<void(HaylenHandle section)> remove;
        std::function<void()> capture;
        std::function<void()> apply;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view key, haylen::storage::SettingsSectionClient section, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(key, section, owner);
        }
        return {};
    }

    void remove(HaylenHandle section) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(section);
        }
    }

    void capture() override {
        calls.emplace_back("capture");
        if (answers.capture) {
            answers.capture();
        }
    }

    void apply() override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply();
        }
    }
};

} // namespace haylen::test
