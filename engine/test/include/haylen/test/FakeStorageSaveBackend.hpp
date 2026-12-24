// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `0debbe6b5719fd9d17e82bae066145ea51cb3ddaf12b98187e62acb5ec1d92d0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/storage/SaveBackendProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.storage.SaveBackend`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageSaveBackend final : public haylen::storage::SaveBackendProvider {
  public:
    struct Answers {
        std::function<void(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done)> uploadSlot;
        std::function<void(std::string_view slot, HaylenCallback done)> downloadSlot;
        std::function<void(std::string_view slot, HaylenCallback done)> removeSlot;
        std::function<void(HaylenCallback done)> listSlots;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) override {
        calls.emplace_back("uploadSlot");
        if (answers.uploadSlot) {
            answers.uploadSlot(slot, bytes, expected, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }

    void downloadSlot(std::string_view slot, HaylenCallback done) override {
        calls.emplace_back("downloadSlot");
        if (answers.downloadSlot) {
            answers.downloadSlot(slot, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }

    void removeSlot(std::string_view slot, HaylenCallback done) override {
        calls.emplace_back("removeSlot");
        if (answers.removeSlot) {
            answers.removeSlot(slot, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }

    void listSlots(HaylenCallback done) override {
        calls.emplace_back("listSlots");
        if (answers.listSlots) {
            answers.listSlots(done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }
};

} // namespace haylen::test
