// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `3473b6077774f3c0059803a8f565d339dd41175cd383cde270ed40444959f21d`.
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
        std::function<void(std::string_view slot, HaylenOwner owner, HaylenCallback answer)> exportSlot;
        std::function<void(std::string_view slot, std::span<const std::byte> bytes, haylen::storage::SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer)> importSlot;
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

    void exportSlot(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("exportSlot");
        if (answers.exportSlot) {
            answers.exportSlot(slot, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void importSlot(std::string_view slot, std::span<const std::byte> bytes, haylen::storage::SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("importSlot");
        if (answers.importSlot) {
            answers.importSlot(slot, bytes, policy, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }
};

} // namespace haylen::test
