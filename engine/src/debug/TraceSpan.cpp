#include "haylen/debug/TraceSpan.hpp"

#include <string>

namespace haylen::debug {

TraceSpan::TraceSpan(std::string_view action, std::string_view subject) : recorder(TraceRecorder::getThreadRecorder()) {
    if (recorder == nullptr) {
        return;
    }

    std::string name;
    name.reserve(action.size() + 1 + subject.size());
    name.append(action).append(" ").append(subject);
    span = recorder->begin(name);
}

TraceSpan::~TraceSpan() {
    if (recorder != nullptr) {
        recorder->end(span);
    }
}

} // namespace haylen::debug
