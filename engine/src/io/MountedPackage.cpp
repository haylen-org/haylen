#include "io/MountedPackage.hpp"

#include <string>
#include <utility>
#include <vector>

#include "io/CompositePackage.hpp"

namespace haylen::io {

MountedPackage::MountedPackage(std::shared_ptr<Package> appPackage) : app(std::move(appPackage)), view(app) {}

void MountedPackage::mount(std::shared_ptr<const Package> layer) {
    mounts.push_back(std::move(layer));
    publish();
}

void MountedPackage::unmount(const Package& layer) {
    std::erase_if(mounts, [&layer](const std::shared_ptr<const Package>& mounted) { return mounted.get() == &layer; });
    publish();
}

void MountedPackage::publish() {
    std::shared_ptr<const Package> next = app;
    if (!mounts.empty()) {
        std::vector<std::shared_ptr<const Package>> layers{app};
        layers.insert(layers.end(), mounts.begin(), mounts.end());
        next = std::make_shared<CompositePackage>(std::string(app->getName()), std::move(layers));
    }

    // The view before leaves outside the lock, so the release of a mounted package that no read holds anymore never runs under it.
    {
        const std::scoped_lock lock(mutex);
        view.swap(next);
    }
}

std::shared_ptr<const Package> MountedPackage::getView() const {
    const std::scoped_lock lock(mutex);
    return view;
}

bool MountedPackage::exists(std::string_view path) const {
    return getView()->exists(path);
}

std::uint64_t MountedPackage::getFileSize(std::string_view path) const {
    return getView()->getFileSize(path);
}

std::unique_ptr<PackageReader> MountedPackage::openReader(std::string_view path) const {
    return getView()->openReader(path);
}

std::vector<std::string> MountedPackage::list(std::string_view directory) const {
    return getView()->list(directory);
}

bool MountedPackage::isLuaBytecode(std::string_view path) const {
    return getView()->isLuaBytecode(path);
}

} // namespace haylen::io
