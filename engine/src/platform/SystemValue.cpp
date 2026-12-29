#include "platform/SystemValue.hpp"

#include "haylen/core/Log.hpp"

namespace haylen::platform {

float SystemValue::check(const Range& range, float value) {
    if (value >= range.least && value <= range.most) {
        return value;
    }

    core::Log::warning("The system tells {} for {}, and Haylen works only with {} to {}, so it uses its own.", value, range.name, range.least, range.most);
    return 0.0F;
}

} // namespace haylen::platform
