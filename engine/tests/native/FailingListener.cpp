#include "FailingListener.hpp"

#include <stdexcept>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EventsClient.hpp"

#if defined(_WIN32)
#define NATIVE_TEST_EXPORT __declspec(dllexport)
#else
#define NATIVE_TEST_EXPORT __attribute__((visibility("default")))
#endif

namespace native_test_plugin {

HaylenCallback FailingListener::make() {
    using Delivery = haylen::core::EventsClient::Delivery;
    return haylen::core::ContractCallback::make<Delivery>([](const Delivery&) { throw std::runtime_error("The listener of the library failed."); });
}

} // namespace native_test_plugin

extern "C" NATIVE_TEST_EXPORT void native_test_failing_listener(HaylenCallback* listener) {
    *listener = native_test_plugin::FailingListener::make();
}
