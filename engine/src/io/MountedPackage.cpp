#include "io/MountedPackage.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/io/Path.hpp"
#include "io/CompositePackage.hpp"

namespace haylen::io {

MountedPackage::MountedPackage(std::shared_ptr<Package> appPackage) : app(std::move(appPackage)), view(std::make_shared<const View>(View{.files = app, .fileSystems = {}})) {}

void MountedPackage::mount(std::shared_ptr<const Package> layer) {
    mounts.push_back(std::move(layer));
    publish();
}

void MountedPackage::unmount(const Package& layer) {
    std::erase_if(mounts, [&layer](const std::shared_ptr<const Package>& mounted) { return mounted.get() == &layer; });
    publish();
}

bool MountedPackage::isCovered(std::string_view path) const {
    return std::ranges::any_of(mounts, [path](const std::shared_ptr<const Package>& layer) { return layer->exists(path); });
}

void MountedPackage::checkScheme(std::string_view scheme) const {
    if (!Path::isScheme(scheme)) {
        throw std::invalid_argument(std::format("The scheme \"{}\" of a file system is no scheme of addresses. Name it with lowercase letters, digits, \"+\", \"-\" and \".\", starting with a letter, such as \"picked-file\".", scheme));
    }

    const auto holder = fileSystems.find(scheme);
    if (holder != fileSystems.end()) {
        throw std::invalid_argument(std::format("The file system \"{}\" reads the addresses of the scheme \"{}\". Give yours a scheme of its own.", holder->second->getName(), scheme));
    }
}

void MountedPackage::mountFileSystem(std::string scheme, std::shared_ptr<const Package> fileSystem) {
    checkScheme(scheme);
    fileSystems.emplace(std::move(scheme), std::move(fileSystem));
    publish();
}

void MountedPackage::unmountFileSystem(const Package& fileSystem) {
    std::erase_if(fileSystems, [&fileSystem](const auto& mounted) { return mounted.second.get() == &fileSystem; });
    publish();
}

void MountedPackage::publish() {
    std::shared_ptr<const Package> files = app;
    if (!mounts.empty()) {
        std::vector<std::shared_ptr<const Package>> layers{app};
        layers.insert(layers.end(), mounts.begin(), mounts.end());
        files = std::make_shared<CompositePackage>(std::string(app->getName()), std::move(layers));
    }

    std::shared_ptr<const View> next = std::make_shared<const View>(View{.files = std::move(files), .fileSystems = fileSystems});

    // The view before leaves outside the lock, so the release of a package or a file system that no read holds anymore never runs under it.
    {
        const std::scoped_lock lock(mutex);
        view.swap(next);
    }
}

std::shared_ptr<const MountedPackage::View> MountedPackage::getView() const {
    const std::scoped_lock lock(mutex);
    return view;
}

const Package* MountedPackage::find(const View& current, std::string_view path) {
    const std::string_view scheme = Path::scheme(path);
    if (scheme.empty()) {
        return current.files.get();
    }

    const auto found = current.fileSystems.find(scheme);
    return found == current.fileSystems.end() ? nullptr : found->second.get();
}

const Package& MountedPackage::require(const View& current, std::string_view path) {
    const Package* files = find(current, path);
    if (files == nullptr) {
        throw std::runtime_error(std::format("No file system reads the address \"{}\". Add the plugin that reads the addresses of \"{}\".", path, Path::scheme(path)));
    }

    return *files;
}

bool MountedPackage::exists(std::string_view path) const {
    const std::shared_ptr<const View> current = getView();
    const Package* files = find(*current, path);
    return files != nullptr && files->exists(path);
}

std::uint64_t MountedPackage::getFileSize(std::string_view path) const {
    const std::shared_ptr<const View> current = getView();
    return require(*current, path).getFileSize(path);
}

std::unique_ptr<PackageReader> MountedPackage::openReader(std::string_view path) const {
    const std::shared_ptr<const View> current = getView();
    return require(*current, path).openReader(path);
}

std::vector<std::string> MountedPackage::list(std::string_view directory) const {
    const std::shared_ptr<const View> current = getView();
    return require(*current, directory).list(directory);
}

bool MountedPackage::isModuleBytecode(std::string_view path) const {
    const std::shared_ptr<const View> current = getView();
    const Package* files = find(*current, path);
    return files != nullptr && files->isModuleBytecode(path);
}

} // namespace haylen::io
