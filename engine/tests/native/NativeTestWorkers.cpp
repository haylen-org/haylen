#include "NativeTestWorkers.hpp"

#include <utility>

namespace native_test_plugin {

bool NativeTestWorkers::hasThreads() {
    return true;
}

void NativeTestWorkers::run(std::function<void()> work) {
    threads.emplace_back(std::move(work));
}

void NativeTestWorkers::end() {
    threads.clear();
}

} // namespace native_test_plugin
