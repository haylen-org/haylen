#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Source.hpp"

namespace haylen::test {

// A source of assets that answers which assets are on the device and brings the others through the functions that the test gives, which call back through the event loop as a source must.
class FakeAssetSource final : public assets::Source {
  public:
    using Bring = std::function<void(std::vector<std::string>, Progress, Completion)>;

    FakeAssetSource(std::function<bool(std::string_view)> local, Bring bring) : localCheck(std::move(local)), bringing(std::move(bring)) {}

    [[nodiscard]] bool isLocal(std::string_view path) const override {
        return localCheck(path);
    }

    void acquire(std::vector<std::string> paths, Progress progress, Completion done) override {
        bringing(std::move(paths), std::move(progress), std::move(done));
    }

  private:
    std::function<bool(std::string_view)> localCheck;
    Bring bringing;
};

} // namespace haylen::test
