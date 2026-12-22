#include "io/ContractPackageReader.hpp"

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::io {

ContractPackageReader::ContractPackageReader(PackageReaderClient file) noexcept : client(file) {}

ContractPackageReader::~ContractPackageReader() {
    client.release();
}

std::uint64_t ContractPackageReader::getSize() const noexcept {
    return client.getSize();
}

// The view lends the memory of the target for the one call, so the reader writes straight into it. A reader that cannot wait answers `waiting` for bytes that have not arrived, which becomes the failure of such a read at the offset.
std::size_t ContractPackageReader::read(std::uint64_t offset, std::span<std::uint8_t> target) {
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(target.data(), target.size(), {});
    try {
        return static_cast<std::size_t>(client.read(offset, view.handle()));
    } catch (const core::ContractError& failure) {
        if (failure.getResult() == HAYLEN_RESULT_WAITING) {
            throw Waiting(failure.what(), offset);
        }

        throw;
    }
}

bool ContractPackageReader::isWaiting(std::uint64_t offset) noexcept {
    return client.isWaiting(offset);
}

} // namespace haylen::io
