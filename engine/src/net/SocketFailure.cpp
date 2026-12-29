#include "net/SocketFailure.hpp"

namespace haylen::net {

// The other reasons, such as a refused connection or a network that is gone, differ by their sentence alone.
Failure::Code SocketFailure::toCode(varn::runtime::FailureCode reason) noexcept {
    switch (reason) {
    case varn::runtime::FailureCode::Timeout:
        return Failure::Code::Timeout;
    case varn::runtime::FailureCode::TooLarge:
        return Failure::Code::TooLarge;
    default:
        return Failure::Code::Failed;
    }
}

} // namespace haylen::net
