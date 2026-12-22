#include "io/LentPackageReader.hpp"

#include <span>
#include <utility>

#include "varn/dataview/DataView.h"

namespace haylen::io {

LentPackageReader::LentPackageReader(std::shared_ptr<PackageReader> lent) noexcept : reader(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
PackageReaderClient LentPackageReader::lend(std::shared_ptr<PackageReader> reader) {
    auto* lent = new LentPackageReader(std::move(reader));
    return lent->getClient();
}

std::uint64_t LentPackageReader::getSize() noexcept {
    return reader->getSize();
}

std::uint64_t LentPackageReader::read(std::uint64_t offset, varn_dataview* target) {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::span<std::uint8_t> memory(reinterpret_cast<std::uint8_t*>(view.data()), view.size());
    return reader->read(offset, memory);
}

bool LentPackageReader::isWaiting(std::uint64_t offset) noexcept {
    return reader->isWaiting(offset);
}

void LentPackageReader::release() noexcept {
    delete this;
}

} // namespace haylen::io
