#include "haylen/3d/graphics/WrittenCopies3D.hpp"

#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void WrittenCopies3D::check() const {
    if (!records.isValid() || !records.getUsage().storage || !records.getUsage().vertex) {
        throw std::invalid_argument("The records of the copies of a batch need a buffer of the usages \"storage\" and \"vertex\", which a compute program writes and the batch draws.");
    }

    if (count > kMaxCount) {
        throw std::invalid_argument(std::format("A batch of written copies draws at most {} copies, not {}.", kMaxCount, count));
    }

    if (records.getSize() / kRecordSize < count) {
        throw std::invalid_argument(std::format("The records of {} copies take {} bytes, and their buffer holds {}.", count, count * kRecordSize, records.getSize()));
    }

    if (!bounds.min.isFinite() || !bounds.max.isFinite() || bounds.isEmpty()) {
        throw std::invalid_argument("The box of the written copies of a batch needs finite corners, the lowest first.");
    }
}

} // namespace haylen::graphics3d
