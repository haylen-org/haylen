#pragma once

#include "haylen/core/LogProvider.hpp"

namespace haylen::core {

// The provider of `haylen.core.Log`, which writes the records of plugins to the log of the engine.
class LogService final : public LogProvider {
  public:
    void write(const LogClient::Record& record) noexcept override;
};

} // namespace haylen::core
