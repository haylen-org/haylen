// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `22fdf679b5e991934fc92cb1f8ac32966d349d2d24cfe3d092f6e0090484abba`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/storage/CloudSavesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.CloudSaves`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageCloudSaves final : public haylen::storage::CloudSavesProvider {
  public:
    struct Answers {
        std::function<void(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer)> push;
        std::function<void(std::string_view backend, std::string_view slot, haylen::storage::SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer)> pull;
        std::function<void(std::string_view backend, HaylenOwner owner, HaylenCallback answer)> list;
        std::function<void(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("push");
        if (answers.push) {
            answers.push(backend, slot, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void pull(std::string_view backend, std::string_view slot, haylen::storage::SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("pull");
        if (answers.pull) {
            answers.pull(backend, slot, policy, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(backend, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(backend, slot, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }
};

} // namespace haylen::test
