#include "graphics/QueuedWork.hpp"

#include <format>
#include <stdexcept>

namespace haylen::graphics {

QueuedWork::Batch::Batch(QueuedWork& owner) : work(owner) {
    work.requireRoom();
    ++work.batches;
}

QueuedWork::Batch::~Batch() {
    --work.batches;
}

void QueuedWork::addPass() {
    requireRoom();
    ++passes;
}

void QueuedWork::addWrite(std::size_t size) {
    requireRoom();
    bytes += size;
}

void QueuedWork::clear() noexcept {
    passes = 0;
    bytes = 0;
}

void QueuedWork::requireRoom() const {
    if (held && batches == 0 && (passes >= kMaxHeldPasses || bytes >= kMaxHeldBytes)) {
        constexpr std::size_t kMegabyte = std::size_t{1024} * 1024;
        throw std::runtime_error(std::format("The app is in the background, where this system runs no work on the GPU, and {} passes or {} megabytes of writes wait already. Stop stepping simulations, dispatching compute programs and writing buffers and images when the app hears \"appBackground\", and go on when it hears \"appActive\".", kMaxHeldPasses, kMaxHeldBytes / kMegabyte));
    }
}

} // namespace haylen::graphics
