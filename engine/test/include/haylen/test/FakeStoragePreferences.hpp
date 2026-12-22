// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `0081a7dcefd2a4a14deedd6c6770b023c714f314486c4ef04a8a5a3e48a2f324`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/PreferencesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.Preferences`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStoragePreferences final : public haylen::storage::PreferencesProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view key)> get;
        std::function<void(std::string_view key, std::string_view value)> set;
        std::function<bool(std::string_view key)> remove;
        std::function<bool(std::string_view key)> has;
        std::function<std::string_view()> getValues;
        std::function<void()> clear;
        std::function<bool()> isDirty;
        std::function<void()> save;
        std::function<void()> load;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view get(std::string_view key) override {
        calls.emplace_back("get");
        if (answers.get) {
            return answers.get(key);
        }
        return {};
    }

    void set(std::string_view key, std::string_view value) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(key, value);
        }
    }

    [[nodiscard]] bool remove(std::string_view key) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            return answers.remove(key);
        }
        return {};
    }

    [[nodiscard]] bool has(std::string_view key) override {
        calls.emplace_back("has");
        if (answers.has) {
            return answers.has(key);
        }
        return {};
    }

    [[nodiscard]] std::string_view getValues() override {
        calls.emplace_back("getValues");
        if (answers.getValues) {
            return answers.getValues();
        }
        return {};
    }

    void clear() override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear();
        }
    }

    [[nodiscard]] bool isDirty() noexcept override {
        calls.emplace_back("isDirty");
        if (answers.isDirty) {
            return answers.isDirty();
        }
        return {};
    }

    void save() override {
        calls.emplace_back("save");
        if (answers.save) {
            answers.save();
        }
    }

    void load() override {
        calls.emplace_back("load");
        if (answers.load) {
            answers.load();
        }
    }
};

} // namespace haylen::test
