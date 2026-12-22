// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c454f95d2c3de145dfedebd8e9ac26cadcbf66b4b1b5f5217608cdeaf9add4e2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/DataViewsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.DataViews`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformDataViews final : public haylen::platform::DataViewsProvider {
  public:
    struct Answers {
        std::function<varn_dataview*(std::uint64_t size)> allocate;
        std::function<void(varn_dataview* view)> retain;
        std::function<void(varn_dataview* view)> release;
        std::function<std::span<const std::byte>(varn_dataview* view)> read;
        std::function<void(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes)> write;
        std::function<std::string_view(varn_dataview* view)> getToken;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] varn_dataview* allocate(std::uint64_t size) override {
        calls.emplace_back("allocate");
        if (answers.allocate) {
            return answers.allocate(size);
        }
        return {};
    }

    void retain(varn_dataview* view) override {
        calls.emplace_back("retain");
        if (answers.retain) {
            answers.retain(view);
        }
    }

    void release(varn_dataview* view) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(view);
        }
    }

    [[nodiscard]] std::span<const std::byte> read(varn_dataview* view) override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read(view);
        }
        return {};
    }

    void write(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(view, offset, bytes);
        }
    }

    [[nodiscard]] std::string_view getToken(varn_dataview* view) override {
        calls.emplace_back("getToken");
        if (answers.getToken) {
            return answers.getToken(view);
        }
        return {};
    }
};

} // namespace haylen::test
