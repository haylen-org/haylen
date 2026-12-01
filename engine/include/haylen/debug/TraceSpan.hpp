#pragma once

#include <cstddef>
#include <string_view>

#include "haylen/debug/TraceRecorder.hpp"

namespace haylen::debug {

// Records a span named after what the calling thread does and what it does it to, such as `decode sprites/hero.png`, into the recorder of the thread for as long as it lives. The span begins when it is made, so a trace written while it lives holds it as a span that has not ended yet. A thread without a recorder records nothing, and the span then costs one read of a thread-local value.
class TraceSpan final {
  public:
    TraceSpan(std::string_view action, std::string_view subject);
    ~TraceSpan();

    TraceSpan(const TraceSpan&) = delete;
    TraceSpan& operator=(const TraceSpan&) = delete;

  private:
    TraceRecorder* recorder;
    std::size_t span = TraceRecorder::kNoSpan;
};

} // namespace haylen::debug
