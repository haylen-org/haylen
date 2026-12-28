#include "assets/ContractConverter.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "assets/ContractRequest.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::assets {

std::vector<std::uint8_t> ContractConverter::convert(Manager::Request& request) const {
    const AssetClient::Request asked = ContractRequest::ask(request);
    Written written;
    try {
        calls->run([&] { client.convert(ContractRequest::lend(std::move(request.bytes)), asked, HaylenSink{.write = &ContractConverter::appendChunk, .user = &written}); });
    } catch (const core::ContractError& failure) {
        const LoadError::Problem problem = failure.getResult() == HAYLEN_RESULT_INVALID ? LoadError::Problem::Options : LoadError::Problem::Unreadable;
        throw LoadError(problem, "The converter of \"" + io::Path::lowercaseExtension(request.path) + "\" files did not convert the asset \"" + request.path + "\". " + failure.what());
    }

    if (written.tooLarge) {
        throw std::runtime_error("The converter of \"" + io::Path::lowercaseExtension(request.path) + "\" files made more bytes from the asset \"" + request.path + "\" than a whole read allows.");
    }

    return std::move(written.bytes);
}

void ContractConverter::appendChunk(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const ConverterClient::Chunk chunk = core::ContractStruct::read<ConverterClient::Chunk>(item);
        auto& written = *static_cast<Written*>(user);
        if (written.tooLarge || chunk.data.size() > io::Package::kMaxReadSize - written.bytes.size()) {
            written.tooLarge = true;
            return;
        }

        const auto* first = reinterpret_cast<const std::uint8_t*>(chunk.data.data());
        written.bytes.insert(written.bytes.end(), first, first + chunk.data.size());
    });
    // clang-format on
}

} // namespace haylen::assets
