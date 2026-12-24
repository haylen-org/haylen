// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `0c632eddd98e8a3ed8b4ab92637fff9290d6786f7c5829b564c26dc2c8a68f77`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/storage/FilesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.Files`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageFiles final : public haylen::storage::FilesProvider {
  public:
    struct Answers {
        std::function<void(std::string_view path, HaylenOwner owner, HaylenCallback answer)> read;
        std::function<void(std::string_view path, std::span<const std::byte> bytes, const haylen::storage::FilesClient::WriteOptions& options, HaylenCallback answer)> write;
        std::function<void(std::string_view path, HaylenOwner owner, HaylenCallback answer)> remove;
        std::function<void(std::string_view folder, HaylenOwner owner, HaylenCallback answer)> list;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void read(std::string_view path, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("read");
        if (answers.read) {
            answers.read(path, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void write(std::string_view path, std::span<const std::byte> bytes, const haylen::storage::FilesClient::WriteOptions& options, HaylenCallback answer) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(path, bytes, options, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(path, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(folder, owner, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }
};

} // namespace haylen::test
