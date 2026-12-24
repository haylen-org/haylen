#include "../NativeTestWorkers.hpp"

namespace native_test_plugin {

bool NativeTestWorkers::hasThreads() {
    return false;
}

void NativeTestWorkers::run(std::function<void()> work) {
    work();
}

void NativeTestWorkers::end() {}

} // namespace native_test_plugin
