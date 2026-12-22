#include "io/LentPackageReader.hpp"

#include <span>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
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

// Bytes that have not arrived cross the contract as its result `waiting`, which the reader on the other side turns back into the failure of a read that cannot wait.
std::uint64_t LentPackageReader::read(std::uint64_t offset, varn_dataview* target) {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::span<std::uint8_t> memory(reinterpret_cast<std::uint8_t*>(view.data()), view.size());
    try {
        return reader->read(offset, memory);
    } catch (const PackageReader::Waiting& waiting) {
        throw core::ContractError(HAYLEN_RESULT_WAITING, waiting.what());
    }
}

bool LentPackageReader::isWaiting(std::uint64_t offset) noexcept {
    return reader->isWaiting(offset);
}

void LentPackageReader::release() noexcept {
    delete this;
}

} // namespace haylen::io
