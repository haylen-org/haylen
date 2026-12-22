#pragma once

#include <string>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Application.hpp"

namespace haylen::core {

// Stands in for an app whose package cannot be opened or whose `haylen.json` is invalid, so its screen explains the problem instead of closing.
class FailedApplication final : public Application {
  public:
    explicit FailedApplication(std::string reason) : error(std::move(reason)) {
        error.setCode(AppError::Code::Package);
    }

    void start(Engine&) override {
        throw error;
    }

  private:
    AppError error;
};

} // namespace haylen::core
