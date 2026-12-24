#pragma once

#include "haylen/core/Failure.hpp"

namespace haylen::core {

// What an exception derives from next to its exception of the standard library when it knows more about its failure than a sentence, such as the reason that an asset did not load, so the code reaches whoever waits for the work that threw it.
class FailureSource {
  public:
    virtual ~FailureSource() = default;

    [[nodiscard]] virtual Failure getFailure() const = 0;

  protected:
    FailureSource() = default;
    FailureSource(const FailureSource&) = default;
    FailureSource& operator=(const FailureSource&) = default;
};

} // namespace haylen::core
