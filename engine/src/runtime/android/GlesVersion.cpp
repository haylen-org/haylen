#include "runtime/android/GlesVersion.hpp"

#include <charconv>
#include <cstdint>

#if defined(__ANDROID__)
#include <sys/system_properties.h>

#include <array>
#include <cstddef>
#endif

namespace haylen::platform::android {

GlesVersion GlesVersion::fromProperty(std::string_view value) {
    std::uint32_t declared = 0;
    std::from_chars(value.data(), value.data() + value.size(), declared);
    return {.major = static_cast<int>(declared >> 16U), .minor = static_cast<int>(declared & 0xFFFFU)};
}

#if defined(__ANDROID__)
GlesVersion GlesVersion::read() {
    std::array<char, PROP_VALUE_MAX> value{};
    const int length = __system_property_get("ro.opengles.version", value.data());
    const GlesVersion declared = fromProperty(std::string_view(value.data(), static_cast<std::size_t>(length)));
    return declared.major >= 3 ? declared : GlesVersion{};
}
#endif

} // namespace haylen::platform::android
