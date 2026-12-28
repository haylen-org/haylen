#include "content/ContractStoreFiles.hpp"

#include <cstddef>
#include <format>
#include <utility>

#include "haylen/content/Error.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::content {

ContractStoreFiles::~ContractStoreFiles() {
    client.release();
}

std::unique_ptr<StoreFiles> ContractStoreFiles::open(const StoreClient& store, std::string_view identifier) {
    return guard(identifier, [&store, identifier] { return std::make_unique<ContractStoreFiles>(store.open(identifier)); });
}

std::optional<std::vector<std::uint8_t>> ContractStoreFiles::read(const std::string& name) const {
    if (!guard(name, [this, &name] { return client.exists(name); })) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(getSize(name)));
    readRange(name, 0, bytes);
    return bytes;
}

void ContractStoreFiles::write(const std::string& name, std::span<const std::uint8_t> bytes) {
    guard(name, [this, &name, bytes] { client.write(name, std::as_bytes(bytes)); });
}

std::uint64_t ContractStoreFiles::append(const std::string& name, std::span<const std::uint8_t> bytes) {
    return guard(name, [this, &name, bytes] { return client.append(name, std::as_bytes(bytes)); });
}

void ContractStoreFiles::sync(const std::string& name) {
    guard(name, [this, &name] { client.sync(name); });
}

void ContractStoreFiles::truncate(const std::string& name, std::uint64_t size) {
    guard(name, [this, &name, size] { client.truncate(name, size); });
}

void ContractStoreFiles::remove(const std::string& name) {
    guard(name, [this, &name] { client.remove(name); });
}

std::uint64_t ContractStoreFiles::getSize(const std::string& name) const {
    return guard(name, [this, &name] { return client.getSize(name); });
}

std::vector<std::string> ContractStoreFiles::list(const std::string& folder) const {
    std::vector<std::string> names;
    guard(folder, [this, &folder, &names] { client.list(folder, HaylenSink{.write = &ContractStoreFiles::collect, .user = &names}); });
    return names;
}

// The view lends the memory of the target for the one call, so the plugin writes the bytes straight into it.
void ContractStoreFiles::readRange(const std::string& name, std::uint64_t offset, std::span<std::uint8_t> target) const {
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(target.data(), target.size(), {});
    guard(name, [this, &name, offset, &view] { client.readRange(name, offset, view.handle()); });
}

std::uint64_t ContractStoreFiles::getAvailableSpace() const {
    return guard("", [this] { return client.getAvailableSpace(); });
}

template <typename Call> auto ContractStoreFiles::guard(std::string_view name, Call&& call) -> decltype(call()) {
    try {
        return std::forward<Call>(call)();
    } catch (const core::ContractError& refusal) {
        const std::string file = name.empty() ? std::string("the content store") : std::format("the file \"{}\" of the content store", name);
        switch (refusal.getResult()) {
        case HAYLEN_RESULT_DENIED:
            throw Error(Error::Code::PermissionDenied, std::format("The device refused the access to {}: {}", file, refusal.what()));
        case HAYLEN_RESULT_OUT_OF_MEMORY:
            throw Error(Error::Code::DiskFull, std::format("The device has no room left for {}: {}", file, refusal.what()));
        default:
            throw Error(Error::Code::CacheCorrupt, std::format("The plugin that keeps the content store failed on {}: {}", file, refusal.what()));
        }
    }
}

void ContractStoreFiles::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const StoreFilesClient::Name listed = core::ContractStruct::read<StoreFilesClient::Name>(item);
        static_cast<std::vector<std::string>*>(user)->emplace_back(listed.name);
    });
    // clang-format on
}

} // namespace haylen::content
