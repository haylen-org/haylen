#include "haylen/content/Error.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::content {

Error::Error(Code errorCode, const std::string& message) : std::runtime_error(message), code(errorCode) {}

Error::Error(Code errorCode, const std::string& message, Details errorDetails) : std::runtime_error(message), code(errorCode), details(std::move(errorDetails)) {}

bool Error::isRetryable() const noexcept {
    switch (code) {
    case Code::Offline:
    case Code::Timeout:
    case Code::Cancelled:
    case Code::NetworkFailed:
    case Code::UpdateInterrupted:
    case Code::DiskFull:
    case Code::CacheCorrupt:
    case Code::StoreAssetUnavailable:
        return true;
    case Code::UnexpectedHttpStatus:
        // A server error, a timeout of the server or a request that came too often may pass, while a missing file or a refused request stays.
        return !details.httpStatus || *details.httpStatus >= 500 || *details.httpStatus == 408 || *details.httpStatus == 429;
    default:
        return false;
    }
}

core::Failure Error::getFailure() const {
    core::Json data{{"retryable", isRetryable()}};
    if (details.httpStatus) {
        data["httpStatus"] = *details.httpStatus;
    }

    if (details.requiredBytes) {
        data["requiredBytes"] = *details.requiredBytes;
    }

    if (details.availableBytes) {
        data["availableBytes"] = *details.availableBytes;
    }

    if (details.overQuota) {
        data["overQuota"] = true;
    }

    for (const auto& [name, value] : {std::pair{"path", &details.path}, {"manifestId", &details.manifestId}, {"packId", &details.packId}, {"contentId", &details.contentId}, {"storedId", &details.storedId}, {"keyId", &details.keyId}, {"platform", &details.platform}, {"platformMessage", &details.platformMessage}, {"sourceCode", &details.sourceCode}}) {
        if (!value->empty()) {
            data[name] = *value;
        }
    }

    return {.code = std::string(getCodeName(code)), .message = what(), .data = std::move(data)};
}

std::string_view Error::getCodeName(Code value) noexcept {
    return core::EnumNames<Code>::name(value);
}

} // namespace haylen::content
