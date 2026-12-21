#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::io {

// The mounts that a registry of the contract adds, the packages of plugins or their file systems, each under the handle that the registry answers and with the end of its owner, which unmounts it. Every mount that stays ends with the entries.
class MountEntries final {
  public:
    explicit MountEntries(std::function<void(const Package&)> unmountAction) : unmount(std::move(unmountAction)) {}
    ~MountEntries();

    MountEntries(const MountEntries&) = delete;
    MountEntries& operator=(const MountEntries&) = delete;

    // Keeps a package that was just mounted under an owner, whose end unmounts it.
    [[nodiscard]] HaylenHandle add(std::shared_ptr<const Package> package, const core::Lifetime& owner);

    // Unmounts the package of the handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a mount that ended, with a sentence that starts with `subject`, such as `The mount 3 of a package`.
    void remove(HaylenHandle handle, std::string_view subject);

  private:
    struct Entry {
        std::shared_ptr<const Package> package;
        core::Connection ending;
    };

    void end(HaylenHandle handle);

    std::function<void(const Package&)> unmount;
    std::map<HaylenHandle, Entry> entries;
    HaylenHandle next = 1;
};

} // namespace haylen::io
