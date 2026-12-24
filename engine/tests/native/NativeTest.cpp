// The C entry points of the test library that the native interop tests and the test project load on every platform, whose names and C types the tests declare. Each one forwards to `NativeTestValues`, which exercises values, structs, buffers, text and callbacks.

#include "NativeTestValues.hpp"

#if defined(_WIN32)
#define NATIVE_TEST_EXPORT __declspec(dllexport)
#else
#define NATIVE_TEST_EXPORT __attribute__((visibility("default")))
#endif

extern "C" NATIVE_TEST_EXPORT std::int32_t native_test_add(std::int32_t a, std::int32_t b) {
    return native_test_plugin::NativeTestValues::add(a, b);
}

extern "C" NATIVE_TEST_EXPORT double native_test_scale(double value, double factor) {
    return native_test_plugin::NativeTestValues::scale(value, factor);
}

extern "C" NATIVE_TEST_EXPORT const char* native_test_origin() {
    return native_test_plugin::NativeTestValues::kOrigin;
}

extern "C" NATIVE_TEST_EXPORT native_test_plugin::NativeTestValues::Point native_test_point_add(native_test_plugin::NativeTestValues::Point a, native_test_plugin::NativeTestValues::Point b) {
    return native_test_plugin::NativeTestValues::addPoints(a, b);
}

extern "C" NATIVE_TEST_EXPORT void native_test_rect_grow(native_test_plugin::NativeTestValues::Rect* rect, float amount) {
    native_test_plugin::NativeTestValues::growRect(*rect, amount);
}

extern "C" NATIVE_TEST_EXPORT void native_test_fill(std::uint8_t* buffer, std::size_t size, std::uint8_t seed) {
    native_test_plugin::NativeTestValues::fill(std::span(buffer, size), seed);
}

extern "C" NATIVE_TEST_EXPORT std::uint32_t native_test_checksum(const std::uint8_t* buffer, std::size_t size) {
    return native_test_plugin::NativeTestValues::checksum(std::span(buffer, size));
}

extern "C" NATIVE_TEST_EXPORT std::int32_t native_test_visit(std::int32_t count, native_test_plugin::NativeTestValues::Visitor visitor) {
    return native_test_plugin::NativeTestValues::visit(count, visitor);
}

extern "C" NATIVE_TEST_EXPORT void native_test_report_later(native_test_plugin::NativeTestValues::Reporter reporter, std::int32_t value) {
    native_test_plugin::NativeTestValues::reportLater(reporter, value);
}
