// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `d9335c1c9e0955208333055cdbb14c249af35c23a4d87cf1a310b827930b6710`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/StoreFilesProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.content.StoreFiles`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentStoreFiles final : public haylen::content::StoreFilesProvider {
  public:
    struct Answers {
        std::function<bool(std::string_view name)> exists;
        std::function<std::uint64_t(std::string_view name)> getSize;
        std::function<void(std::string_view name, std::uint64_t offset, varn_dataview* target)> readRange;
        std::function<void(std::string_view name, std::span<const std::byte> data)> write;
        std::function<std::uint64_t(std::string_view name, std::span<const std::byte> data)> append;
        std::function<void(std::string_view name)> sync;
        std::function<void(std::string_view name, std::uint64_t size)> truncate;
        std::function<void(std::string_view name)> remove;
        std::function<void(std::string_view folder, HaylenSink names)> list;
        std::function<std::uint64_t()> getAvailableSpace;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool exists(std::string_view name) override {
        calls.emplace_back("exists");
        if (answers.exists) {
            return answers.exists(name);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getSize(std::string_view name) override {
        calls.emplace_back("getSize");
        if (answers.getSize) {
            return answers.getSize(name);
        }
        return {};
    }

    void readRange(std::string_view name, std::uint64_t offset, varn_dataview* target) override {
        calls.emplace_back("readRange");
        if (answers.readRange) {
            answers.readRange(name, offset, target);
        }
    }

    void write(std::string_view name, std::span<const std::byte> data) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(name, data);
        }
    }

    [[nodiscard]] std::uint64_t append(std::string_view name, std::span<const std::byte> data) override {
        calls.emplace_back("append");
        if (answers.append) {
            return answers.append(name, data);
        }
        return {};
    }

    void sync(std::string_view name) override {
        calls.emplace_back("sync");
        if (answers.sync) {
            answers.sync(name);
        }
    }

    void truncate(std::string_view name, std::uint64_t size) override {
        calls.emplace_back("truncate");
        if (answers.truncate) {
            answers.truncate(name, size);
        }
    }

    void remove(std::string_view name) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(name);
        }
    }

    void list(std::string_view folder, HaylenSink names) override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(folder, names);
        }
    }

    [[nodiscard]] std::uint64_t getAvailableSpace() override {
        calls.emplace_back("getAvailableSpace");
        if (answers.getAvailableSpace) {
            return answers.getAvailableSpace();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
