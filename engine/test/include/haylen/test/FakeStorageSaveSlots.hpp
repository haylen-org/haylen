// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `224111ada0bb0de76279a563625e1ef27a38b236fcbb5a9e746d2307de622d27`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/storage/SaveSlotsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.SaveSlots`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageSaveSlots final : public haylen::storage::SaveSlotsProvider {
  public:
    struct Answers {
        std::function<void(const haylen::storage::SaveSlotsClient::Save& save, HaylenCallback answer)> write;
        std::function<void(std::string_view slot, HaylenOwner owner, HaylenCallback answer)> read;
        std::function<void(std::string_view slot, HaylenOwner owner, HaylenCallback answer)> remove;
        std::function<void(HaylenOwner owner, HaylenCallback answer)> list;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void write(const haylen::storage::SaveSlotsClient::Save& save, HaylenCallback answer) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(save, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void read(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("read");
        if (answers.read) {
            answers.read(slot, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void remove(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(slot, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void list(HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }
};

} // namespace haylen::test
