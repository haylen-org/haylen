#include "haylen/assets/Manager.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iterator>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/assets/ContractAsset.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/debug/TraceSpan.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"
#include "io/RecordingPackage.hpp"

namespace haylen::assets {

struct Manager::Publisher {
    explicit Publisher(core::EventBus& eventBus) : events(&eventBus) {}

    template <typename Published> void publish(const std::string& type, const std::string& path) {
        const std::scoped_lock lock(mutex);
        if (events != nullptr) {
            events->post(Published{.type = type, .path = path});
        }
    }

    std::mutex mutex;
    core::EventBus* events;
};

struct Manager::Releases {
    // Takes the asset of a plugin, which goes at once on the frame thread and once nothing drains anymore, or waits for the next drain.
    void letGo(std::shared_ptr<ContractAsset> asset) {
        if (core::FrameThread::isCurrent()) {
            return;
        }

        const std::scoped_lock lock(mutex);
        if (!ended) {
            waiting.push_back(std::move(asset));
        }
    }

    // The assets go outside the lock, since the plugin may let more of them go.
    void drain(bool last = false) {
        std::vector<std::shared_ptr<ContractAsset>> gone;
        const std::scoped_lock lock(mutex);
        gone.swap(waiting);
        ended = ended || last;
    }

    std::mutex mutex;
    std::vector<std::shared_ptr<ContractAsset>> waiting;
    bool ended = false;
};

Manager::Manager(io::Package& contentPackage, core::JobSystem& jobSystem, core::EventBus& eventBus) : package(contentPackage), jobs(jobSystem), publisher(std::make_shared<Publisher>(eventBus)), releases(std::make_shared<Releases>()) {
    ids.read(package);
}

void Manager::addEvents(core::TypeRegistry& types) {
    types.add<AssetLoaded>();
    types.add<AssetUnloaded>();
    types.add<AssetReloaded>();
    types.add<AssetChanged>();
}

Manager::~Manager() {
    const std::scoped_lock lock(publisher->mutex);
    publisher->events = nullptr;
}

core::Connection Manager::addLoader(Loader type, std::type_index held, core::Lifetime owner, bool replacing) {
    return core::Connection(enterLoader(std::move(type), held, std::move(owner), replacing));
}

std::shared_ptr<Manager::TypeEntry> Manager::enterLoader(Loader type, std::type_index held, core::Lifetime owner, bool replacing) {
    if (type.name.empty() || !type.normalize || !type.decode || !type.finalize || !type.view) {
        throw std::invalid_argument("An asset type needs a name, an option normalizer, a decoder, a finalizer and the view of the value that its loads hand out.");
    }

    for (const std::string& option : type.options) {
        if (std::ranges::find(kReservedOptions, option) != kReservedOptions.end()) {
            throw std::invalid_argument("The asset type \"" + type.name + "\" names the option \"" + option + "\", which every load keeps for itself. Give the option of the type another name.");
        }
    }

    const std::shared_ptr<const TypeEntry> current = findType(type.name);
    if (!replacing && current && !current->owner.isRetiring()) {
        throw std::invalid_argument("The asset type \"" + type.name + "\" exists already. A plugin that changes how it loads replaces it by its name.");
    }

    if (replacing && !current) {
        throw std::invalid_argument("No asset type is named \"" + type.name + "\", so there is none to replace.");
    }

    if (replacing && current->held != held) {
        throw std::invalid_argument("The asset type \"" + type.name + "\" makes another kind of object, so a type that replaces it must make the same kind.");
    }

    for (std::string& extension : type.extensions) {
        extension = readExtension(type.name, extension);
    }

    if (replacing && type.extensions.empty()) {
        type.extensions = current->type.extensions;
    }

    auto entry = std::make_shared<TypeEntry>();
    entry->order = ++typesAdded;
    entry->held = held;
    entry->kind = replacing ? current->kind : nullptr;
    entry->owner = std::move(owner);
    std::vector<std::shared_ptr<TypeEntry>>& stack = types[type.name];
    entry->type = std::move(type);
    std::erase_if(stack, [](const std::shared_ptr<TypeEntry>& added) { return !added->isConnected(); });
    stack.push_back(entry);
    return entry;
}

// The kind keeps how the type of the engine loads now, so a type that a plugin puts in its place still finds it.
void Manager::enterKind(Kind kind, std::type_index held) {
    const auto found = types.find(kind.type);
    if (found == types.end() || found->second.empty() || !found->second.back()->isConnected()) {
        throw std::invalid_argument("No asset type is named \"" + kind.type + "\", so no type of a plugin can hand out its value.");
    }

    TypeEntry& entry = *found->second.back();
    if (entry.held != held) {
        throw std::invalid_argument("The asset type \"" + kind.type + "\" makes another kind of object, so a type of a plugin cannot hand it out as \"" + kind.value + "\".");
    }

    kind.loader = entry.type;
    kind.held = held;
    entry.kind = std::make_shared<const Kind>(std::move(kind));
}

std::shared_ptr<const Manager::Kind> Manager::findKind(std::string_view value) const {
    for (const auto& [name, stack] : types) {
        const std::shared_ptr<const TypeEntry> entry = findType(name);
        if (entry && entry->kind && entry->kind->value == value) {
            return entry->kind;
        }
    }

    return nullptr;
}

std::string Manager::getKind(std::string_view type) const {
    const std::shared_ptr<const TypeEntry> entry = getType(type);
    return entry->kind ? entry->kind->type : entry->type.name;
}

core::Connection Manager::addContractType(ContractLoader type, std::string_view value, core::Lifetime owner, bool replacing) {
    if (value.empty()) {
        return addLoader(erase(std::move(type)), typeid(std::shared_ptr<ContractAsset>), std::move(owner), replacing);
    }

    const std::shared_ptr<const Kind> kind = findKind(value);
    if (!kind) {
        throw std::invalid_argument("The asset type \"" + type.name + "\" hands out the value \"" + std::string(value) + "\", which no asset type of the engine shares. Name a type such as \"Texture\", or none for a value of the plugin.");
    }

    if (type.reload) {
        throw std::invalid_argument("The asset type \"" + type.name + "\" hands out the value \"" + kind->value + "\" of the engine, which the engine reloads in place from an asset that the type decodes again. Leave its \"reloads\" false.");
    }

    Loader loader = erase(std::move(type));
    shareKind(loader, kind);
    const bool renews = kind->renew || loader.restore;
    const std::shared_ptr<TypeEntry> entry = enterLoader(std::move(loader), kind->held, std::move(owner), replacing);
    entry->kind = kind;
    entry->renews = renews;
    kindsShared = true;
    return core::Connection(entry);
}

void Manager::shareKind(Loader& loader, const std::shared_ptr<const Kind>& kind) const {
    for (const std::string& option : kind->loader.options) {
        if (std::ranges::find(loader.options, option) == loader.options.end()) {
            loader.options.push_back(option);
        }
    }

    loader.guards.insert(loader.guards.end(), kind->loader.guards.begin(), kind->loader.guards.end());

    // clang-format off
    loader.normalize = [kind](const core::Json& given) {
        const std::vector<std::string>& shared = kind->loader.options;
        core::Json own = core::Json::object();
        core::Json ofKind = core::Json::object();
        for (const auto& [key, value] : given.items()) {
            (std::ranges::find(shared, key) == shared.end() ? own : ofKind)[key] = value;
        }

        core::Json normalized = kind->loader.normalize(ofKind);
        normalized.update(own);
        return normalized;
    };
    loader.finalize = [kind, freed = releases, finalize = std::move(loader.finalize)](std::shared_ptr<void> decoded, const Request& request) {
        auto asset = std::static_pointer_cast<ContractAsset>(finalize(std::move(decoded), request));
        ContractAsset* made = asset.get();
        const std::shared_ptr<void> keeper(made, [asset = std::move(asset), freed](void*) mutable { freed->letGo(std::move(asset)); });
        const HaylenInstance value = made->getValue();
        std::shared_ptr<void> resource = value.pointer != nullptr && value.type == kind->valueId ? kind->adopt(keeper, value.pointer, request) : nullptr;
        if (!resource) {
            throw std::runtime_error("The asset type \"" + request.type + "\" of a plugin made no object of the type \"" + kind->value + "\" for the asset \"" + request.path + "\". Report it to the author of the plugin.");
        }

        return resource;
    };
    // clang-format on
    loader.view = kind->loader.view;
    loader.restore = kind->loader.restore;
    loader.hold = kind->loader.hold;
}

Manager::Value Manager::getValue(std::string_view type, const std::shared_ptr<void>& asset) const {
    const std::shared_ptr<const TypeEntry> entry = findType(type);
    if (!entry || !entry->kind) {
        return {};
    }

    return {.type = entry->kind->valueId, .object = entry->kind->view(entry->kind->loader.view, asset)};
}

std::string Manager::resolveType(std::string_view type, std::string_view path) const {
    const std::shared_ptr<const TypeEntry> asked = kindsShared ? findType(type) : nullptr;
    if (!asked || !asked->kind || asked->kind->type != type) {
        return std::string(type);
    }

    std::string found = findTypeForExtension(io::Path::lowercaseExtension(path));
    const std::shared_ptr<const TypeEntry> loading = findType(found);
    return loading && loading->kind == asked->kind ? found : std::string(type);
}

std::shared_ptr<const Manager::TypeEntry> Manager::findType(std::string_view name) const {
    const auto found = types.find(std::string(name));
    if (found == types.end()) {
        return nullptr;
    }

    for (auto entry = found->second.rbegin(); entry != found->second.rend(); ++entry) {
        if ((*entry)->isConnected() && !(*entry)->isBlocked()) {
            return *entry;
        }
    }

    return nullptr;
}

std::shared_ptr<const Manager::TypeEntry> Manager::getType(std::string_view name) const {
    std::shared_ptr<const TypeEntry> entry = findType(name);
    if (!entry) {
        throw LoadError(LoadError::Problem::UnknownType, "The asset type \"" + std::string(name) + "\" does not exist. Load the asset with a type that the engine or a plugin of the app adds.");
    }

    return entry;
}

void Manager::requireHeld(const TypeEntry& entry, std::type_index held) {
    if (entry.held != held) {
        throw LoadError(LoadError::Problem::OtherKind, "The asset type \"" + entry.type.name + "\" makes another kind of object than the one asked for. Load the asset as the kind of object that its type makes.");
    }
}

bool Manager::hasType(std::string_view name) const noexcept {
    return findType(name) != nullptr;
}

std::string Manager::readExtension(std::string_view type, std::string_view extension) {
    if (extension.size() < 2 || io::Path::extension(extension) != extension) {
        throw std::invalid_argument("The extension \"" + std::string(extension) + "\" of the asset type \"" + std::string(type) + "\" is not the end of a file name. Name it with its one dot, such as \".opus\".");
    }

    return io::Path::lowercaseExtension(extension);
}

core::Connection Manager::addExtensions(std::string_view type, std::vector<std::string> added, core::Lifetime owner) {
    return enterExtensions(type, std::move(added), nullptr, std::move(owner));
}

core::Connection Manager::addConverter(std::string_view type, std::vector<std::string> added, Converter converter, core::Lifetime owner) {
    if (added.empty() || !converter) {
        throw std::invalid_argument("A converter of files into the asset type \"" + std::string(type) + "\" needs at least one extension and the function that converts their bytes.");
    }

    return enterExtensions(type, std::move(added), std::make_shared<const Converter>(std::move(converter)), std::move(owner));
}

core::Connection Manager::enterExtensions(std::string_view type, std::vector<std::string> added, std::shared_ptr<const Converter> converter, core::Lifetime owner) {
    if (!hasType(type)) {
        throw std::invalid_argument("No asset type is named \"" + std::string(type) + "\", so no extension can load as it.");
    }

    for (std::string& extension : added) {
        extension = readExtension(type, extension);
    }

    for (const std::string& extension : added) {
        Conversion conversion{.type = std::string(type), .extension = extension};
        if (converter && std::ranges::find(conversions, conversion) == conversions.end()) {
            conversions.push_back(std::move(conversion));
        }
    }

    auto entry = std::make_shared<ExtensionEntry>();
    entry->type = std::string(type);
    entry->extensions = std::move(added);
    entry->converter = std::move(converter);
    entry->owner = std::move(owner);
    std::erase_if(extensions, [](const std::shared_ptr<ExtensionEntry>& kept) { return !kept->isConnected(); });
    extensions.push_back(entry);
    return core::Connection(entry);
}

std::string Manager::findTypeForExtension(std::string_view extension) const {
    for (auto entry = extensions.rbegin(); entry != extensions.rend(); ++entry) {
        const ExtensionEntry& added = **entry;
        if (added.isConnected() && !added.isBlocked() && hasType(added.type) && std::ranges::find(added.extensions, extension) != added.extensions.end()) {
            return added.type;
        }
    }

    std::shared_ptr<const TypeEntry> last;
    for (const auto& [name, stack] : types) {
        const std::shared_ptr<const TypeEntry> entry = findType(name);
        const bool loads = entry && std::ranges::find(entry->type.extensions, extension) != entry->type.extensions.end();
        if (loads && (!last || entry->order > last->order)) {
            last = entry;
        }
    }

    if (last) {
        return last->type.name;
    }

    const auto left = std::ranges::find_if(conversions.rbegin(), conversions.rend(), [this, extension](const Conversion& conversion) { return conversion.extension == extension && hasType(conversion.type); });
    return left == conversions.rend() ? std::string() : left->type;
}

std::shared_ptr<const Manager::Converter> Manager::findConverter(std::string_view type, std::string_view path) const {
    if (conversions.empty()) {
        return nullptr;
    }

    const std::string extension = io::Path::lowercaseExtension(path);
    for (auto entry = extensions.rbegin(); entry != extensions.rend(); ++entry) {
        const ExtensionEntry& added = **entry;
        if (added.isConnected() && !added.isBlocked() && added.type == type && std::ranges::find(added.extensions, extension) != added.extensions.end()) {
            return added.converter;
        }
    }

    const std::shared_ptr<const TypeEntry> source = findType(type);
    const bool readsAsItIs = source && std::ranges::find(source->type.extensions, extension) != source->type.extensions.end();
    const Conversion conversion{.type = std::string(type), .extension = extension};
    if (readsAsItIs || std::ranges::find(conversions, conversion) == conversions.end()) {
        return nullptr;
    }

    // clang-format off
    return std::make_shared<const Converter>([conversion](Request& request) -> std::vector<std::uint8_t> {
        throw LoadError(LoadError::Problem::Unreadable, "The asset \"" + request.path + "\" needs the converter of \"" + conversion.extension + "\" files into the asset type \"" + conversion.type + "\", which left with its plugin. Keep the plugin that adds the converter while the app loads these files.");
    });
    // clang-format on
}

// The bytes that the converter made take the place of those of the file, so a decoder that runs again for the files beside the asset converts nothing again.
void Manager::convert(Request& request, const Loader& loader) {
    if (!request.converter) {
        return;
    }

    const debug::TraceSpan span("convert", request.path);
    const std::shared_ptr<const Converter> converter = std::move(request.converter);
    std::vector<std::uint8_t> bytes = (*converter)(request);
    if (bytes.size() > io::Package::kMaxReadSize) {
        throw std::runtime_error("The converter of \"" + io::Path::lowercaseExtension(request.path) + "\" files made " + std::to_string(bytes.size()) + " bytes from the asset \"" + request.path + "\", more than a whole read allows.");
    }

    request.converted = true;
    if (loader.streams && loader.streams(request.options)) {
        request.bytes.clear();
        request.reader = std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes)));
        return;
    }

    request.bytes = std::move(bytes);
}

void Manager::readConverted(Request& request, const Loader& loader, const std::function<void()>& step) {
    convert(request, loader);
    if (!request.converted) {
        step();
        return;
    }

    const std::string subject = "The converter of \"" + io::Path::lowercaseExtension(request.path) + "\" files made bytes from the asset \"" + request.path + "\" that the asset type \"" + request.type + "\" does not load. ";
    try {
        step();
    } catch (const LoadError& failure) {
        throw LoadError(failure.getProblem(), subject + failure.what());
    } catch (const io::PackageReader::Waiting&) {
        throw;
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const core::Json::exception& failure) {
        throw LoadError(LoadError::Problem::Unreadable, subject + describeJson(failure, request));
    } catch (const std::exception& failure) {
        throw LoadError(LoadError::Problem::Unreadable, subject + failure.what());
    }
}

std::string Manager::findTypeForPath(std::string_view path) const {
    return findTypeForExtension(io::Path::lowercaseExtension(ids.resolve(path)));
}

std::string Manager::getTypeForPath(std::string_view path) const {
    std::string type = findTypeForPath(path);
    if (!type.empty()) {
        return type;
    }

    throw LoadError(LoadError::Problem::UnknownType, "No asset type handles the file \"" + std::string(path) + "\". Pass its type or use an extension that an asset type handles.");
}

Manager::Reload Manager::reload(std::string_view path) {
    const std::vector<std::string> changed{std::string(path)};
    const Outcome outcome = reloadFiles(changed).front();
    if (outcome.failure) {
        std::rethrow_exception(outcome.failure);
    }

    return outcome.reload;
}

std::vector<Manager::FileReload> Manager::reload(std::span<const std::string> paths) {
    const std::vector<Outcome> outcomes = reloadFiles(paths);
    std::vector<FileReload> files;
    for (std::size_t index = 0; index < paths.size(); ++index) {
        FileReload& file = files.emplace_back(FileReload{.path = paths[index], .reload = outcomes[index].reload});
        if (!outcomes[index].failure) {
            continue;
        }

        try {
            std::rethrow_exception(outcomes[index].failure);
        } catch (const LoadError& failure) {
            file.error = failure;
        } catch (const std::exception& failure) {
            file.error = LoadError(LoadError::Problem::Unreadable, core::ExceptionText::describe(failure, "The asset \"" + paths[index] + "\" did not reload."));
        }
    }

    return files;
}

std::vector<Manager::Outcome> Manager::reloadFiles(std::span<const std::string> paths) {
    std::vector<std::string> changed;
    for (const std::string& path : paths) {
        changed.push_back(locate(path));
    }

    for (auto& [key, loading] : pending) {
        loading.changed.insert(loading.changed.end(), changed.begin(), changed.end());
    }

    // A type may load other assets while it reloads one, so the order is taken before any of them reloads.
    std::unordered_set<std::string> seen;
    std::vector<std::string> order;
    for (const auto& [key, entry] : cache) {
        orderByUses(key, seen, order);
    }

    // The assets that left the cache, with the place of the file that made them leave, whose users load them again.
    std::unordered_map<std::string, std::size_t> gone;
    std::vector<Outcome> outcomes(changed.size());
    for (const std::string& key : order) {
        const auto found = cache.find(key);
        const std::optional<std::size_t> file = found == cache.end() ? std::nullopt : findChange(found->second, changed, gone);
        if (!file) {
            continue;
        }

        Outcome& outcome = outcomes[*file];
        const std::string type = found->second.type;
        const std::string path = found->second.path;
        const std::shared_ptr<void> asset = found->second.asset.lock();
        const std::shared_ptr<const TypeEntry> source = findType(type);
        if (!asset || !source || (!source->type.reload && !source->renews)) {
            gone.emplace(key, *file);
            cache.erase(found);
            if (asset) {
                ++outcome.reload.stale;
                publisher->publish<AssetChanged>(type, path);
            }

            continue;
        }

        try {
            reloadInPlace(key, asset, *source, changed[*file]);
            ++outcome.reload.inPlace;
            publisher->publish<AssetReloaded>(type, path);
        } catch (...) {
            if (!outcome.failure) {
                outcome.failure = std::current_exception();
            }
        }
    }

    return outcomes;
}

void Manager::orderByUses(const std::string& key, std::unordered_set<std::string>& seen, std::vector<std::string>& order) const {
    const auto found = cache.find(key);
    if (found == cache.end() || !seen.insert(key).second) {
        return;
    }

    for (const Taken& used : found->second.uses.assets) {
        orderByUses(used.key, seen, order);
    }

    order.push_back(key);
}

std::optional<std::size_t> Manager::findChange(const Cached& entry, std::span<const std::string> changed, const std::unordered_map<std::string, std::size_t>& gone) const {
    std::size_t first = changed.size();
    // clang-format off
    const auto reach = [&changed, &first](const std::string& path) {
        const auto place = static_cast<std::size_t>(std::ranges::find(changed, path) - changed.begin());
        first = std::min(first, place);
    };
    // clang-format on
    reach(entry.path);
    std::ranges::for_each(entry.uses.files, reach);
    for (const Taken& used : entry.uses.assets) {
        if (const auto left = gone.find(used.key); left != gone.end()) {
            first = std::min(first, left->second);
        } else if (!findCached(used.key)) {
            reach(used.path);
        }
    }

    return first < changed.size() ? std::optional(first) : std::nullopt;
}

void Manager::reloadInPlace(const std::string& key, const std::shared_ptr<void>& asset, const TypeEntry& source, const std::string& changed) {
    const Cached entry = cache.at(key);
    Request fresh{.type = entry.type, .path = entry.path, .options = entry.options, .package = std::make_shared<const io::RecordingPackage>(package)};
    Uses uses;
    try {
        const Recording recording(recordings, uses);
        fresh.converter = findConverter(fresh.type, fresh.path);
        readFile(fresh, isStreamed(fresh, source.type));
        if (source.renews) {
            const std::shared_ptr<void> made = makeResource(fresh, source.type, uses);
            if (source.kind->renew) {
                source.kind->renew(asset, made, fresh);
            } else {
                source.type.restore(asset, made);
            }
        } else {
            readConverted(fresh, source.type, [&] { source.type.reload(asset, fresh); });
        }
    } catch (const std::exception& failure) {
        const std::vector<std::string> companions = listCompanions(fresh);
        if (const auto found = cache.find(key); found != cache.end()) {
            Uses& known = found->second.uses;
            known.assets.insert(known.assets.end(), uses.assets.begin(), uses.assets.end());
            known.files.insert(known.files.end(), companions.begin(), companions.end());
        }

        if (entry.path == changed) {
            throw;
        }

        const auto* error = dynamic_cast<const LoadError*>(&failure);
        throw LoadError(error != nullptr ? error->getProblem() : LoadError::Problem::Unreadable, "The asset \"" + entry.path + "\" stays as it was after a change of the file \"" + changed + "\", which it uses. " + core::ExceptionText::describe(failure));
    }

    uses.files = listCompanions(fresh);
    if (const auto found = cache.find(key); found != cache.end()) {
        found->second.uses = std::move(uses);
        ++found->second.reloads;
    }
}

std::optional<std::vector<Manager::Use>> Manager::getDependencies(std::string_view type, std::string_view path, const core::Json& options) const {
    const Request loading = makeRequest(type, path, options);
    const auto found = cache.find(assetKey(loading));
    if (found == cache.end() || found->second.asset.expired()) {
        return std::nullopt;
    }

    std::vector<Use> uses;
    // clang-format off
    const auto add = [&uses](Use use) {
        if (std::ranges::find(uses, use) == uses.end()) {
            uses.push_back(std::move(use));
        }
    };
    // clang-format on
    for (const Taken& used : found->second.uses.assets) {
        add({.type = used.type, .path = used.path});
    }

    for (const std::string& file : found->second.uses.files) {
        add({.type = {}, .path = file});
    }

    return uses;
}

Manager::Recording::Recording(std::vector<Uses*>& active, Uses& uses) : recordings(active) {
    recordings.push_back(&uses);
}

Manager::Recording::~Recording() {
    recordings.pop_back();
}

void Manager::recordUse(const std::string& key, const Request& request) {
    if (!recordings.empty()) {
        recordings.back()->take(key, request);
    }
}

void Manager::Uses::take(const std::string& key, const Request& request) {
    if (std::ranges::find(assets, key, &Taken::key) == assets.end()) {
        assets.push_back({.key = key, .type = request.type, .path = request.path});
    }
}

// Every request that decodes reads through a package that keeps the files it opened.
void Manager::Request::expect(const std::vector<std::string>& paths) const {
    const auto& recording = static_cast<const io::RecordingPackage&>(*package);
    for (const std::string& file : paths) {
        recording.expect(io::Path::asset(file));
    }
}

// The addresses of the file systems of plugins are the paths of their assets already, and a file outside the content folders is no asset, so nothing reloads it.
std::vector<std::string> Manager::listCompanions(const Request& request) {
    std::vector<std::string> companions;
    for (const std::string& file : static_cast<const io::RecordingPackage&>(*request.package).getFiles()) {
        std::string asset = io::Path::scheme(file).empty() ? io::Path::findAsset(file) : file;
        if (!asset.empty() && asset != request.path) {
            companions.push_back(std::move(asset));
        }
    }

    return companions;
}

std::optional<std::string> Manager::findLacking(const Request& request) const {
    std::vector<std::string> companions = listCompanions(request);
    const auto lacking = std::ranges::find_if(companions, [this](const std::string& file) { return !isLocal(file); });
    return lacking == companions.end() ? std::nullopt : std::optional(std::move(*lacking));
}

void Manager::requireCompanions(const Request& request) const {
    if (const std::optional<std::string> lacking = findLacking(request)) {
        throw LoadError(LoadError::Problem::NotLocal, "The asset \"" + request.path + "\" needs the file \"" + *lacking + "\", which is not on the device yet, since it downloads when the app asks for it. Load the asset with \"loadAsync\" or a preload group, which bring its files first.");
    }
}

void Manager::restore() {
    std::vector<Restore> live;
    for (const auto& [key, entry] : cache) {
        const std::shared_ptr<const TypeEntry> source = findType(entry.type);
        std::shared_ptr<void> asset = entry.asset.lock();
        if (asset && !source && entry.restores) {
            reportLeft(entry.type, entry.path);
        }

        if (asset && source && source->type.restore) {
            live.push_back({.key = key, .type = entry.type, .path = entry.path, .asset = std::move(asset), .reloads = entry.reloads, .holds = isLocal(entry.path)});
        }
    }

    restartUpload();
    for (const Restore& restore : live) {
        if (restore.holds) {
            restoring.push_back(restore.path);
        }
    }

    // clang-format off
    for (Restore& restore : live) {
        const Request request{.type = restore.type, .path = restore.path, .options = cache.at(restore.key).options, .restores = true};
        startLoad(request, {.done = [this, restore = std::move(restore)](const Loaded& made) {
            if (restore.holds) {
                restoring.erase(std::ranges::find(restoring, restore.path));
            }

            finishRestore(restore, made);
        }});
    }
    // clang-format on
}

// An upload that outlasted the budget of its frame made its first objects on the lost device, where the assets of the cache are not, so it starts again from its file. An asset from memory keeps copies of what its objects hold, so it goes on from its next step.
void Manager::restartUpload() {
    if (uploads.empty() || !uploads.front().begun || uploads.front().request->inMemory) {
        return;
    }

    const Upload upload = std::move(uploads.front());
    uploads.pop_front();
    bringAndDecode(upload.request, upload.key, upload.source);
}

void Manager::reportLeft(std::string_view type, std::string_view path) {
    core::Log::error("The asset \"{}\" did not come back after the graphics device was lost, since its asset type \"{}\" left with its plugin. Keep the plugin that adds the type while the app uses its assets.", path, type);
}

// A type that left while its asset loaded has nothing to restore it with, so the asset stays as the lost GPU device left it, and one that a reload changed meanwhile holds its new contents already.
void Manager::finishRestore(const Restore& restore, const Loaded& made) const {
    const auto cached = cache.find(restore.key);
    if (cached != cache.end() && cached->second.reloads != restore.reloads) {
        return;
    }

    if (!made.isOk()) {
        core::Log::error("The asset \"{}\" did not come back after the graphics device was lost. {}", restore.path, made.getFailure().what());
        return;
    }

    const std::shared_ptr<const TypeEntry> source = findType(restore.type);
    if (!source || !source->type.restore) {
        reportLeft(restore.type, restore.path);
        return;
    }

    try {
        source->type.restore(restore.asset, made.getValue());
    } catch (const std::exception& failure) {
        core::Log::error("The asset \"{}\" did not come back after the graphics device was lost. {}", restore.path, core::ExceptionText::describe(failure));
    }
}

std::string Manager::loadKey(const Request& request) {
    return request.type + "|" + request.path + "|" + request.options.dump();
}

std::string Manager::assetKey(const Request& request) const {
    const std::shared_ptr<const TypeEntry> source = findType(request.type);
    return source ? assetKey(request, source->type) : loadKey(request);
}

std::string Manager::assetKey(const Request& request, const Loader& loader) {
    core::Json options = request.options;
    std::ranges::for_each(loader.guards, [&options](const std::string& guard) { options.erase(guard); });
    return request.type + "|" + request.path + "|" + options.dump();
}

Manager::Request Manager::makeRequest(std::string_view typeName, std::string_view path, const core::Json& options) const {
    std::string located = locate(path);
    std::string type = resolveType(typeName, located);
    core::Json normalized = normalizeOptions(type, options);
    return {.type = std::move(type), .path = std::move(located), .options = std::move(normalized)};
}

// The name of bytes in memory stands for the path of a file, never for an id.
Manager::Request Manager::makeMemoryRequest(std::string_view typeName, std::string_view name, std::vector<std::uint8_t> bytes, const core::Json& options) const {
    std::string path = io::Path::normalizeAsset(name);
    std::string type = resolveType(typeName, path);
    core::Json normalized = normalizeOptions(type, options);
    Request request{.type = std::move(type), .path = std::move(path), .options = std::move(normalized)};
    request.inMemory = true;
    request.converter = findConverter(request.type, request.path);
    if (isStreamed(request, getType(request.type)->type)) {
        request.reader = std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes)));
        return request;
    }

    request.bytes = std::move(bytes);
    return request;
}

std::shared_ptr<void> Manager::decodeResource(Request request) {
    const std::shared_ptr<const TypeEntry> source = getType(request.type);
    Uses uses;
    return makeResource(request, source->type, uses);
}

std::shared_ptr<void> Manager::makeResource(Request& request, const Loader& loader, Uses& uses) {
    const Recording recording(recordings, uses);
    request.package = std::make_shared<const io::RecordingPackage>(package);
    std::shared_ptr<void> decoded;
    try {
        decoded = decode(request, loader);
    } catch (const LoadError&) {
        requireCompanions(request);
        throw;
    } catch (const io::PackageReader::Waiting&) {
        requireCompanions(request);
        throw makeWaitingError(request);
    }

    requireCompanions(request);

    // The dependencies stay cached while the finalizer takes them.
    std::vector<std::shared_ptr<void>> held;
    if (loader.dependencies) {
        std::vector<Dependency> needed;
        create(request, [&] { needed = loader.dependencies(decoded, request); });
        for (const Dependency& dependency : needed) {
            held.push_back(loadResource(dependency.type, dependency.path, dependency.options));
        }
    }

    std::shared_ptr<void> asset = finalize(std::move(decoded), request, loader);
    uses.files = listCompanions(request);
    return asset;
}

std::shared_ptr<void> Manager::findCached(const std::string& key) const {
    const auto found = cache.find(key);
    return found == cache.end() ? nullptr : found->second.asset.lock();
}

std::shared_ptr<void> Manager::askCached(const std::string& key) {
    const auto found = cache.find(key);
    if (found == cache.end()) {
        return nullptr;
    }

    std::shared_ptr<void> asset = found->second.asset.lock();
    if (asset) {
        found->second.asked = std::chrono::steady_clock::now();
    }

    return asset;
}

// A script that loads an asset in every frame, such as in its "draw", holds it only until the collector of its language runs, so an asset that comes back that soon would load from its file again and again and hold up a frame each time.
void Manager::addCached(const std::string& key, Cached made, const std::shared_ptr<void>& asset) {
    const auto now = std::chrono::steady_clock::now();
    const auto before = cache.find(key);
    if (before != cache.end() && now - before->second.asked < kReturnTime) {
        made.kept = asset;
        keptKeys.push_back(key);
    }

    made.asked = now;
    cache.insert_or_assign(key, std::move(made));
    if (cache.size() > sweepSize) {
        std::erase_if(cache, [](const auto& entry) { return entry.second.asset.expired(); });
        sweepSize = std::max(kFirstSweep, cache.size() * 2);
    }

    if (keptKeys.size() <= kMaxReturned) {
        return;
    }

    // A changed file may have taken the entry of a key out of the cache.
    std::erase_if(keptKeys, [this](const std::string& kept) { return !cache.contains(kept); });
    const auto oldest = std::ranges::min_element(keptKeys, {}, [this](const std::string& kept) { return cache.at(kept).asked; });
    cache.at(*oldest).kept.reset();
    keptKeys.erase(oldest);
}

void Manager::releaseKept() {
    if (keptKeys.empty()) {
        return;
    }

    // clang-format off
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(keptKeys, [this, now](const std::string& key) {
        const auto found = cache.find(key);
        if (found == cache.end()) {
            return true;
        }

        if (now - found->second.asked < kReturnTime) {
            return false;
        }

        found->second.kept.reset();
        return true;
    });
    // clang-format on
}

std::shared_ptr<void> Manager::findResource(std::string_view typeName, std::string_view path, const core::Json& options) const {
    const Request loading = makeRequest(typeName, path, options);
    return findCached(assetKey(loading));
}

// The manager refuses the options that the type does not name, so a type validates only the values of its own. A null value is a load without options, as a `core::Json` that C++ leaves empty.
core::Json Manager::normalizeOptions(std::string_view typeName, const core::Json& options) const {
    const std::shared_ptr<const TypeEntry> source = getType(typeName);
    const core::Json given = options.is_null() ? core::Json::object() : options;
    if (!given.is_object()) {
        throw LoadError(LoadError::Problem::Options, "The options of the asset type \"" + source->type.name + "\" must be an object of named options.");
    }

    for (const auto& [key, value] : given.items()) {
        if (std::ranges::find(source->type.options, key) == source->type.options.end()) {
            throw LoadError(LoadError::Problem::Options, "Unknown option \"" + key + "\"." + core::SimilarName::ask(key, source->type.options));
        }
    }

    try {
        return source->type.normalize(given);
    } catch (const std::invalid_argument& failure) {
        throw LoadError(LoadError::Problem::Options, failure.what());
    }
}

std::shared_ptr<void> Manager::loadResource(std::string_view typeName, std::string_view path, const core::Json& options) {
    Request loading = makeRequest(typeName, path, options);
    const std::shared_ptr<const TypeEntry> source = getType(loading.type);
    const Loader& assetType = source->type;
    const std::string key = assetKey(loading, assetType);
    recordUse(key, loading);
    if (std::shared_ptr<void> cached = askCached(key)) {
        return cached;
    }

    if (std::ranges::find(running, key) != running.end()) {
        throw makeCycleError(loading.path);
    }

    requireLocal(loading.path);
    loading.converter = findConverter(loading.type, loading.path);
    readFile(loading, isStreamed(loading, assetType));
    running.push_back(key);
    Uses uses;
    std::shared_ptr<void> made;
    try {
        made = makeResource(loading, assetType, uses);
    } catch (...) {
        running.pop_back();
        throw;
    }

    running.pop_back();
    std::shared_ptr<void> asset = track(std::move(made), loading, assetType);
    addCached(key, {.asset = asset, .type = loading.type, .path = loading.path, .options = loading.options, .uses = std::move(uses), .restores = assetType.restore != nullptr}, asset);
    return asset;
}

bool Manager::waitsFor(const std::string& key, const std::string& other) const {
    std::vector<std::string> reached{key};
    for (std::size_t next = 0; next < reached.size(); ++next) {
        if (reached[next] == other) {
            return true;
        }

        const auto found = pending.find(reached[next]);
        if (found == pending.end()) {
            continue;
        }

        for (const std::string& needed : found->second.needs) {
            if (std::ranges::find(reached, needed) == reached.end()) {
                reached.push_back(needed);
            }
        }
    }

    return false;
}

LoadError Manager::makeCycleError(std::string_view path) {
    return {LoadError::Problem::Creation, "The asset \"" + std::string(path) + "\" needs itself through the files that it names, so none of them can load. Take the file that leads back to it out of one of them."};
}

std::shared_ptr<void> Manager::track(std::shared_ptr<void> asset, const Request& request, const Loader& loader) const {
    publisher->publish<AssetLoaded>(request.type, request.path);

    // The deleter of the returned pointer holds the asset, so it runs when the last holder lets go, on whatever thread that is.
    // clang-format off
    std::shared_ptr<void> tracked{asset.get(), [inner = asset, weak = std::weak_ptr<Publisher>(publisher), type = request.type, path = request.path](void*) mutable {
        inner.reset();

        if (const std::shared_ptr<Publisher> owner = weak.lock()) {
            owner->publish<AssetUnloaded>(type, path);
        }
    }};
    // clang-format on
    if (loader.hold) {
        loader.hold(tracked);
    }

    return tracked;
}

void Manager::startLoad(Request request, Waiter waiter) {
    if (request.isApart()) {
        const std::shared_ptr<const TypeEntry> source = getType(request.type);
        startApart(std::move(request), source, std::move(waiter));
        return;
    }

    // Callbacks always run later on the frame thread, so callers never see them run inside the call itself.
    if (std::shared_ptr<void> cached = askCached(assetKey(request))) {
        jobs.postToFrame([done = std::move(waiter.done), cached] { done(cached); });
        return;
    }

    const std::string key = loadKey(request);
    if (const auto loading = pending.find(key); loading != pending.end()) {
        loading->second.waiters.push_back(std::move(waiter));
        return;
    }

    const std::shared_ptr<const TypeEntry> source = getType(request.type);
    pending[key].waiters.push_back(std::move(waiter));
    bringAndDecode(std::make_shared<Request>(std::move(request)), key, source);
}

void Manager::startApart(Request request, const std::shared_ptr<const TypeEntry>& source, Waiter waiter) {
    const std::string key = std::string(kApartKey) + std::to_string(++loadsApart);
    pending[key].waiters.push_back(std::move(waiter));
    bringAndDecode(std::make_shared<Request>(std::move(request)), key, source);
}

// An asset whose bytes are not on the device comes down first, and then loads like any other.
void Manager::bringAndDecode(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source) {
    loading->package = std::make_shared<const io::RecordingPackage>(package);
    if (!loading->converted) {
        loading->converter = findConverter(loading->type, loading->path);
    }

    if (loading->inMemory || isLocal(loading->path)) {
        readAndDecode(loading, key, source);
        return;
    }

    bringFiles(loading, key, source, {loading->path});
}

// A load that nothing waits for anymore by the time its files arrived ends here.
void Manager::bringFiles(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source, const std::vector<std::string>& files) {
    std::string beside;
    for (const std::string& file : files) {
        if (file != loading->path) {
            beside += (beside.empty() ? "\"" : ", \"") + file + "\"";
        }
    }

    // clang-format off
    acquire(files, {}, [this, owner = lifetime.getLifetime(), loading, key, source, beside](const core::Result<void>& brought) {
        if (owner.isEnded()) {
            return;
        }

        if (!isWanted(key)) {
            pending.erase(key);
            return;
        }

        if (brought.isOk()) {
            readAndDecode(loading, key, source);
            return;
        }

        const std::string& error = brought.getFailure().message;
        const std::string message = beside.empty() ? error : "The asset \"" + loading->path + "\" needs files that did not come down: " + beside + ". " + error;
        jobs.postToFrame([this, owner, key, loading, source, message] {
            if (!owner.isEnded()) {
                uploads.push_back({.key = key, .request = loading, .source = source, .error = LoadError(LoadError::Problem::Download, message)});
            }
        });
    });
    // clang-format on
}

void Manager::readAndDecode(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source) {
    // The file is read on the I/O pool, where waiting on the disk blocks no decoding, then decoded on the task pool and queued on the frame thread, where `finalizePending` creates its GPU resources within the upload budget. An asset that streams decodes on the I/O pool as well, since its decoder reads the file.
    // clang-format off
    const auto deliver = [this, owner = lifetime.getLifetime(), key, loading, source](std::shared_ptr<void> decoded, std::optional<LoadError> error) {
        jobs.postToFrame([this, owner, key, loading, source, decoded = std::move(decoded), error = std::move(error)]() mutable {
            if (!owner.isEnded()) {
                finishDecode({.key = key, .request = loading, .source = source, .decoded = std::move(decoded), .error = std::move(error)});
            }
        });
    };
    const auto decodeFile = [this, key, loading, source, deliver] {
        std::shared_ptr<void> decoded;
        std::optional<LoadError> error;
        try {
            decoded = decode(*loading, source->type);
        } catch (const io::PackageReader::Waiting& waiting) {
            park(loading, key, source, waiting.getOffset());
            return;
        } catch (const LoadError& failure) {
            error = failure;
        }

        deliver(std::move(decoded), std::move(error));
    };

    jobs.schedule([this, key, loading, source, decodeFile, deliver, streamed = isStreamed(*loading, source->type)] {
        try {
            if (!loading->inMemory && !loading->converted) {
                readArrived(*loading, streamed);
            }
        } catch (const io::PackageReader::Waiting& waiting) {
            park(loading, key, source, waiting.getOffset());
            return;
        } catch (const LoadError& failure) {
            deliver(nullptr, failure);
            return;
        }

        if (streamed) {
            decodeFile();
            return;
        }

        jobs.schedule(decodeFile);
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

// A load that nothing waits for anymore is given up before it brings more files, loads its dependencies or makes its asset. A file that a source brought and that is still not on the device fails the load, whatever the decoder made without it.
void Manager::finishDecode(Upload upload) {
    if (!isWanted(upload.key)) {
        pending.erase(upload.key);
        return;
    }

    if (bringCompanions(upload)) {
        return;
    }

    if (const std::optional<std::string> lacking = findLacking(*upload.request)) {
        upload.decoded.reset();
        upload.error = LoadError(LoadError::Problem::Download, "The asset \"" + upload.request->path + "\" needs the file \"" + *lacking + "\", which did not reach the device.");
    }

    queueUpload(std::move(upload));
}

// Only the decoder knows the files that an asset names, so they come down after it asked for them, and what it made without them is dropped, since a decoder may go on without a file that it could not read. The list of the files decides and never the error, which a decoder may wrap. A file that arrived while the decoder ran may have failed it as well, so the decoder runs again then too. A file that no package holds counts as on the device, and every round adds a file, so the rounds end.
bool Manager::bringCompanions(const Upload& upload) {
    if (findSource() == nullptr) {
        return false;
    }

    std::vector<std::string>& known = pending.at(upload.key).companions;
    std::vector<std::string> missing;
    bool grew = false;
    for (std::string& file : listCompanions(*upload.request)) {
        if (std::ranges::find(known, file) != known.end()) {
            continue;
        }

        grew = true;
        known.push_back(file);
        if (!isLocal(file)) {
            missing.push_back(std::move(file));
        }
    }

    if (!missing.empty()) {
        bringFiles(upload.request, upload.key, upload.source, missing);
        return true;
    }

    if (grew && upload.error) {
        readAndDecode(upload.request, upload.key, upload.source);
        return true;
    }

    return false;
}

// The file may have been read before it changed, and no reload finds an asset that is not in the cache yet.
bool Manager::readAgain(const Upload& upload) {
    const std::vector<std::string> changed = std::exchange(pending.at(upload.key).changed, {});
    Request& request = *upload.request;
    if (changed.empty() || request.isApart()) {
        return false;
    }

    std::vector<std::string> read = listCompanions(request);
    read.push_back(request.path);
    std::ranges::transform(upload.uses.assets, std::back_inserter(read), &Taken::path);
    if (std::ranges::find_first_of(changed, read) == changed.end()) {
        return false;
    }

    request.bytes.clear();
    request.reader.reset();
    request.converted = false;
    bringAndDecode(upload.request, upload.key, upload.source);
    return true;
}

// The dependencies load like direct loads, whose callbacks run later on the frame thread, and the asset waits for the last of them, failing with the error of the first one that fails.
void Manager::queueUpload(Upload upload) {
    const Loader& assetType = upload.source->type;
    std::vector<Dependency> needed;
    if (assetType.dependencies && upload.decoded) {
        try {
            create(*upload.request, [&] { needed = assetType.dependencies(upload.decoded, *upload.request); });
        } catch (const LoadError& failure) {
            upload.error = failure;
        }
    }

    if (needed.empty()) {
        uploads.push_back(std::move(upload));
        return;
    }

    auto waiting = std::make_shared<Upload>(std::move(upload));
    auto left = std::make_shared<std::size_t>(needed.size());
    // clang-format off
    const auto arrive = [this, owner = lifetime.getLifetime(), waiting, left](const Loaded& asset) {
        if (owner.isEnded()) {
            return;
        }

        if (asset.isOk()) {
            waiting->held.push_back(asset.getValue());
        } else if (!waiting->error) {
            waiting->error = asset.getFailure();
        }

        if (--*left == 0) {
            uploads.push_back(std::move(*waiting));
        }
    };
    // clang-format on
    for (const Dependency& dependency : needed) {
        try {
            Request request = makeRequest(dependency.type, dependency.path, dependency.options);
            const std::string neededKey = loadKey(request);
            if (waitsFor(neededKey, waiting->key)) {
                throw makeCycleError(request.path);
            }

            waiting->uses.take(assetKey(request), request);
            pending[waiting->key].needs.push_back(neededKey);
            startLoad(std::move(request), {.done = arrive});
        } catch (const LoadError& failure) {
            arrive(failure);
        }
    }
}

std::shared_ptr<void> Manager::decode(Request& request, const Loader& loader) {
    const debug::TraceSpan span("decode", request.path);
    try {
        std::shared_ptr<void> decoded;
        readConverted(request, loader, [&] { decoded = loader.decode(request); });
        return decoded;
    } catch (const LoadError&) {
        throw;
    } catch (const io::PackageReader::Waiting&) {
        throw;
    } catch (const core::Json::exception& failure) {
        throw LoadError(LoadError::Problem::Unreadable, describeJson(failure, request));
    } catch (const std::exception& failure) {
        throw LoadError(LoadError::Problem::Unreadable, explain(failure, request.path));
    }
}

std::shared_ptr<void> Manager::finalize(std::shared_ptr<void> decoded, const Request& request, const Loader& loader) {
    const debug::TraceSpan span("create", request.path);
    static_cast<void>(advanceUpload(decoded, request, loader, Deadline::max()));
    std::shared_ptr<void> asset;
    create(request, [&] { asset = loader.finalize(std::move(decoded), request); });
    return asset;
}

bool Manager::advanceUpload(const std::shared_ptr<void>& decoded, const Request& request, const Loader& loader, Deadline deadline) {
    if (!loader.upload) {
        return true;
    }

    const debug::TraceSpan span("upload", request.path);
    bool done = false;
    // clang-format off
    create(request, [&] {
        do {
            done = loader.upload(decoded, request);
        } while (!done && std::chrono::steady_clock::now() < deadline);
    });
    // clang-format on
    return done;
}

void Manager::create(const Request& request, const std::function<void()>& step) {
    try {
        step();
    } catch (const LoadError&) {
        throw;
    } catch (const core::Json::exception& failure) {
        throw LoadError(LoadError::Problem::Unreadable, describeJson(failure, request));
    } catch (const std::exception& failure) {
        throw LoadError(LoadError::Problem::Creation, explain(failure, request.path));
    }
}

std::string Manager::explain(const std::exception& failure, std::string_view path) {
    return core::ExceptionText::describe(failure, "The asset \"" + std::string(path) + "\" did not load.");
}

std::string Manager::describeJson(const core::Json::exception& failure, const Request& request) {
    const std::string_view text(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size());
    return core::JsonValidator::describe(failure, text, "The asset \"" + request.path + "\"");
}

bool Manager::isStreamed(const Request& request, const Loader& assetType) {
    return !request.converter && !request.converted && assetType.streams && assetType.streams(request.options);
}

LoadError Manager::makeWaitingError(const Request& request) {
    return {LoadError::Problem::Unreadable, "The asset \"" + request.path + "\" comes from a source whose bytes this platform cannot wait for. Load it with \"loadAsync\" or a preload group, which go on once its bytes arrived."};
}

// A load that returns the asset at once never waits for bytes that a reader cannot wait for, such as those of a file of the network on a page.
void Manager::readFile(Request& request, bool streamed) const {
    try {
        if (streamed) {
            request.reader = package.openAssetReader(request.path);
            return;
        }

        request.bytes = package.readAsset(request.path);
    } catch (const io::PackageReader::Waiting&) {
        throw makeWaitingError(request);
    } catch (const std::exception& failure) {
        throw LoadError(findReadProblem(request.path), explain(failure, request.path));
    }
}

// The span names the path of the file in the package, as the span of every whole read of the package does, while the spans of the later steps name the asset.
void Manager::readArrived(Request& request, bool streamed) const {
    try {
        if (!request.reader) {
            request.reader = package.openAssetReader(request.path);
        }

        if (streamed) {
            return;
        }

        const debug::TraceSpan span("read", io::Path::asset(request.path));
        const std::uint64_t size = request.reader->getSize();
        if (size > io::Package::kMaxReadSize) {
            throw std::runtime_error("The asset \"" + request.path + "\" holds " + std::to_string(size) + " bytes, more than a whole read allows. Load it as a stream or read it in ranges instead.");
        }

        readMissing(*request.reader, request.path, 0, static_cast<std::size_t>(size), request.bytes);
        request.reader.reset();
    } catch (const io::PackageReader::Waiting&) {
        throw;
    } catch (const std::exception& failure) {
        throw LoadError(findReadProblem(request.path), explain(failure, request.path));
    }
}

// A file system that knows whether a file exists only once it opens, such as one of the network, answers no question of it, so its failures read as a file that did not read.
LoadError::Problem Manager::findReadProblem(std::string_view path) const {
    try {
        return package.assetExists(path) ? LoadError::Problem::Unreadable : LoadError::Problem::NotFound;
    } catch (const std::exception&) {
        return LoadError::Problem::Unreadable;
    }
}

void Manager::park(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source, std::uint64_t offset) {
    // clang-format off
    jobs.postToFrame([this, owner = lifetime.getLifetime(), loading, key, source, offset] {
        if (!owner.isEnded()) {
            parked.push_back({.key = key, .request = loading, .source = source, .offset = offset, .deadline = std::chrono::steady_clock::now() + kArrivalWait});
        }
    });
    // clang-format on
}

// A load that nothing waits for anymore ends here, and one whose bytes did not arrive in time fails.
void Manager::resumeParked() {
    if (parked.empty()) {
        return;
    }

    resuming.swap(parked);
    const auto now = std::chrono::steady_clock::now();
    for (Parked& load : resuming) {
        if (!isWanted(load.key)) {
            pending.erase(load.key);
            continue;
        }

        const bool arrived = load.request->reader == nullptr || !load.request->reader->isWaiting(load.offset);
        if (arrived) {
            readAndDecode(load.request, load.key, load.source);
            continue;
        }

        if (now >= load.deadline) {
            queueUpload({.key = load.key, .request = load.request, .source = load.source, .error = LoadError(LoadError::Problem::Unreadable, describeLate(load.request->path))});
            continue;
        }

        parked.push_back(std::move(load));
    }

    resuming.clear();
}

void Manager::acquireAsync(std::vector<std::string> paths, std::function<void(core::Result<void, LoadError>)> callback, core::Lifetime owner) {
    callback = owner.guard(std::move(callback));
    std::vector<std::string> missing;
    for (std::string& path : paths) {
        std::string normalized = locate(path);
        if (!isLocal(normalized) && std::ranges::find(missing, normalized) == missing.end()) {
            missing.push_back(std::move(normalized));
        }
    }

    if (missing.empty()) {
        callback({});
        return;
    }

    // clang-format off
    acquire(std::move(missing), {}, [owner = lifetime.getLifetime(), callback = std::move(callback)](const core::Result<void>& brought) {
        if (!owner.isEnded()) {
            callback(brought.isOk() ? core::Result<void, LoadError>() : core::Result<void, LoadError>(LoadError(LoadError::Problem::Download, brought.getFailure().message)));
        }
    });
    // clang-format on
}

core::Connection Manager::addSource(std::shared_ptr<Source> value, core::Lifetime owner) {
    std::erase_if(sources, [](const std::shared_ptr<SourceLink>& link) { return !link->isConnected(); });
    const std::shared_ptr<SourceLink>& link = sources.emplace_back(std::make_shared<SourceLink>(std::move(value), std::move(owner)));
    return core::Connection(link);
}

Source* Manager::findSource() const {
    const auto answering = std::ranges::find_if(sources.rbegin(), sources.rend(), [](const std::shared_ptr<SourceLink>& link) { return link->isConnected() && !link->isBlocked(); });
    return answering == sources.rend() ? nullptr : (*answering)->source.get();
}

bool Manager::isLocal(std::string_view path) const {
    const Source* source = findSource();
    return source == nullptr || source->isLocal(path);
}

// Only paths that the source does not hold reach it, so a source answers every call that reaches here.
void Manager::acquire(std::vector<std::string> paths, Source::Progress progress, Source::Completion done) const {
    findSource()->acquire(std::move(paths), std::move(progress), std::move(done));
}

void Manager::requireLocal(std::string_view path) const {
    if (!isLocal(path)) {
        throw LoadError(LoadError::Problem::NotLocal, "The asset \"" + std::string(path) + "\" is not on the device yet, since it downloads when the app asks for it. Load it with \"loadAsync\" or a preload group, which bring it first.");
    }
}

void Manager::finish(const std::string& key, const Loaded& asset) {
    std::vector<Waiter> waiters;
    if (const auto found = pending.find(key); found != pending.end()) {
        waiters = std::move(found->second.waiters);
        pending.erase(found);
    }

    core::FailureList failures;
    for (const Waiter& waiter : waiters) {
        failures.attempt([&] { waiter.done(asset); });
    }

    failures.raise();
}

bool Manager::isWanted(const std::string& key) const {
    const auto found = pending.find(key);
    if (found == pending.end()) {
        return false;
    }

    return std::ranges::any_of(found->second.waiters, [](const Waiter& waiter) { return !waiter.isWanted || waiter.isWanted(); });
}

std::string Manager::text(std::string_view path) const {
    const std::string located = locate(path);
    requireLocal(located);
    return package.readAssetText(located);
}

std::vector<std::uint8_t> Manager::bytes(std::string_view path) const {
    const std::string located = locate(path);
    requireLocal(located);
    return package.readAsset(located);
}

std::vector<std::uint8_t> Manager::bytes(std::string_view path, std::uint64_t offset, std::size_t size) const {
    const std::string located = locate(path);
    requireLocal(located);
    return package.readAssetRange(located, offset, size);
}

void Manager::bytesAsync(std::string_view path, BytesCallback callback, core::Lifetime owner) {
    readBytes(locate(path), std::nullopt, owner.guard(std::move(callback)));
}

void Manager::bytesAsync(std::string_view path, std::uint64_t offset, std::size_t size, BytesCallback callback, core::Lifetime owner) {
    readBytes(locate(path), std::pair(offset, size), owner.guard(std::move(callback)));
}

void Manager::readBytes(std::string path, std::optional<std::pair<std::uint64_t, std::size_t>> range, BytesCallback callback) {
    const auto reading = std::make_shared<Reading>(Reading{.path = std::move(path), .range = range, .done = std::move(callback)});
    if (isLocal(reading->path)) {
        startReading(reading);
        return;
    }

    // Bytes that are not on the device come down first, as for any asynchronous load.
    // clang-format off
    acquire({reading->path}, {}, [this, owner = lifetime.getLifetime(), reading](const core::Result<void>& brought) {
        if (owner.isEnded()) {
            return;
        }

        if (brought.isOk()) {
            startReading(reading);
            return;
        }

        reading->done(LoadError(LoadError::Problem::Download, brought.getFailure().message));
    });
    // clang-format on
}

// The job hands its reading back to the frame thread, so the callback, which may hold values of scripts, never goes on a worker.
void Manager::startReading(std::shared_ptr<Reading> reading) {
    // clang-format off
    jobs.schedule([this, owner = lifetime.getLifetime(), reading = std::move(reading)]() mutable {
        std::optional<LoadError> error;
        bool waiting = false;
        try {
            readRange(*reading);
        } catch (const io::PackageReader::Waiting& stopped) {
            reading->offset = stopped.getOffset();
            waiting = true;
        } catch (const std::exception& failure) {
            error = LoadError(findReadProblem(reading->path), explain(failure, reading->path));
        }

        jobs.postToFrame([this, owner, reading = std::move(reading), error = std::move(error), waiting] {
            if (owner.isEnded()) {
                return;
            }

            if (waiting) {
                reading->deadline = std::chrono::steady_clock::now() + kArrivalWait;
                parkedReadings.push_back(reading);
                return;
            }

            using Bytes = core::Result<std::vector<std::uint8_t>, LoadError>;
            reading->done(error ? Bytes(*error) : Bytes(std::move(reading->bytes)));
        });
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void Manager::readRange(Reading& reading) const {
    const debug::TraceSpan span("read", io::Path::asset(reading.path));
    if (!reading.reader) {
        reading.reader = package.openAssetReader(reading.path);
    }

    const std::uint64_t size = reading.reader->getSize();
    const std::uint64_t offset = reading.range ? std::min(reading.range->first, size) : 0;
    const std::uint64_t count = reading.range ? std::min<std::uint64_t>(reading.range->second, size - offset) : size;
    if (count > io::Package::kMaxReadSize) {
        const std::string bytes = std::to_string(count) + " bytes";
        throw std::runtime_error(reading.range ? "The range of " + bytes + " of the asset \"" + reading.path + "\" is more than one read allows. Read it in smaller ranges instead." : "The asset \"" + reading.path + "\" holds " + bytes + ", more than a whole read allows. Read it in ranges instead.");
    }

    readMissing(*reading.reader, reading.path, offset, static_cast<std::size_t>(count), reading.bytes);
}

// The bytes that a read wrote before it stopped at bytes that had not arrived stay, so the next read starts where it stopped.
void Manager::readMissing(io::PackageReader& reader, std::string_view path, std::uint64_t offset, std::size_t size, std::vector<std::uint8_t>& bytes) {
    bytes.reserve(size);
    while (bytes.size() < size) {
        const std::size_t start = bytes.size();
        bytes.resize(size);
        std::size_t count = 0;
        try {
            count = reader.read(offset + start, std::span(bytes).subspan(start));
        } catch (const io::PackageReader::Waiting& waiting) {
            const std::uint64_t arrived = std::clamp<std::uint64_t>(waiting.getOffset(), offset + start, offset + size);
            bytes.resize(static_cast<std::size_t>(arrived - offset));
            throw;
        }

        bytes.resize(start + count);
        if (count == 0) {
            throw std::runtime_error("The file of the asset \"" + std::string(path) + "\" ended before its size, so it changed while the app read it.");
        }
    }
}

// A reading whose bytes arrived goes on, and one whose bytes did not arrive in time fails.
void Manager::resumeReadings() {
    const std::vector<std::shared_ptr<Reading>> waiting = std::exchange(parkedReadings, {});
    const auto now = std::chrono::steady_clock::now();
    core::FailureList failures;
    for (const std::shared_ptr<Reading>& reading : waiting) {
        if (!reading->reader || !reading->reader->isWaiting(reading->offset)) {
            startReading(reading);
        } else if (now >= reading->deadline) {
            failures.attempt([&] { reading->done(LoadError(LoadError::Problem::Unreadable, describeLate(reading->path))); });
        } else {
            parkedReadings.push_back(reading);
        }
    }

    failures.raise();
}

std::string Manager::describeLate(std::string_view path) {
    return "The bytes of the asset \"" + std::string(path) + "\" did not arrive in " + std::to_string(kArrivalWait.count()) + " seconds.";
}

std::uint64_t Manager::getFileSize(std::string_view path) const {
    return package.getAssetSize(locate(path));
}

// A reference to an id that no asset has names no file of the package.
bool Manager::exists(std::string_view path) const {
    if (AssetIds::isReference(path) && !ids.findPath(path.substr(AssetIds::kPrefix.size()))) {
        return false;
    }

    return package.assetExists(locate(path));
}

std::string Manager::locate(std::string_view path) const {
    return io::Path::normalizeAsset(ids.resolve(path));
}

void Manager::readIds() {
    ids.read(package);
}

std::vector<std::string> Manager::list(std::string_view directory) const {
    return package.listAssets(directory);
}

void Manager::defineGroup(std::string name, std::vector<GroupManifest::Entry> entries) {
    Group& group = groups[name];
    if (group.entries == entries) {
        return;
    }

    // The preloads that wait for the group get the assets of its new entries, which are checked before anything changes.
    std::vector<Request> requests;
    if (group.loading) {
        requests = makeGroupRequests(entries);
    }

    group.entries = std::move(entries);
    group.loaded = false;
    group.completed = 0;
    group.downloaded = 0.0F;

    if (group.loading) {
        startGroup(name, std::move(requests));
    }
}

void Manager::defineGroups(const core::JsonReader& manifest) {
    for (auto& [name, entries] : GroupManifest::read(manifest)) {
        defineGroup(name, std::move(entries));
    }
}

std::vector<GroupManifest::Entry> Manager::expand(const std::vector<GroupManifest::Entry>& entries) const {
    std::vector<GroupManifest::Entry> expanded;
    for (const GroupManifest::Entry& entry : entries) {
        if (!entry.path.ends_with('/')) {
            const std::string path = locate(entry.path);
            expanded.push_back({.path = path, .type = entry.type.empty() ? getTypeForPath(path) : entry.type, .options = entry.options});
            continue;
        }

        // Folder entries include every file that a registered asset type understands.
        for (const std::string& file : package.listAssets(entry.path)) {
            const bool known = !findTypeForExtension(io::Path::lowercaseExtension(file)).empty();
            if (known) {
                expanded.push_back({.path = file, .type = entry.type.empty() ? getTypeForPath(file) : entry.type, .options = entry.options});
            }
        }
    }

    return expanded;
}

std::vector<std::string> Manager::getGroupPaths(std::string_view group) const {
    const auto found = groups.find(std::string(group));
    if (found == groups.end()) {
        throw std::invalid_argument("The asset group \"" + std::string(group) + "\" is not defined.");
    }

    std::vector<std::string> paths;
    for (const GroupManifest::Entry& entry : expand(found->second.entries)) {
        paths.push_back(entry.path);
    }

    return paths;
}

std::string Manager::GroupFailure::describe() const {
    return path.empty() ? std::string(error.what()) : path + ": " + error.what();
}

void Manager::preload(std::string_view name, GroupProgress progress, GroupCompletion completion, core::Lifetime owner) {
    progress = owner.guard(std::move(progress));
    completion = owner.guard(std::move(completion));
    const auto found = groups.find(std::string(name));
    if (found == groups.end()) {
        throw std::invalid_argument("The asset group \"" + std::string(name) + "\" is not defined.");
    }

    // A group whose load left assets out loads again, where what it holds answers at once and only what failed is asked for.
    Group& group = found->second;
    if (group.loaded && group.failures.empty()) {
        // clang-format off
        jobs.postToFrame([progress = std::move(progress), completion = std::move(completion)] {
            if (progress) {
                progress(1.0F);
            }

            if (completion) {
                completion({});
            }
        });
        // clang-format on
        return;
    }

    // A group that starts to load turns every entry into a request before it changes, so entries that are not valid leave no listener behind and never leave the group loading.
    std::vector<Request> requests;
    if (!group.loading) {
        requests = makeGroupRequests(group.entries);
    }

    if (progress) {
        group.progressListeners.push_back(std::move(progress));
    }

    if (completion) {
        group.completionListeners.push_back(std::move(completion));
    }

    if (!group.loading) {
        startGroup(std::string(name), std::move(requests));
    }
}

std::vector<Manager::Request> Manager::makeGroupRequests(const std::vector<GroupManifest::Entry>& entries) const {
    std::vector<Request> requests;
    for (const GroupManifest::Entry& entry : expand(entries)) {
        requests.push_back(makeRequest(entry.type, entry.path, entry.options));
    }

    return requests;
}

void Manager::startGroup(const std::string& groupName, std::vector<Request> requests) {
    Group& group = groups.at(groupName);

    // What the group holds stays until the load ends, so an asset that its earlier entries name too never loads again.
    std::ranges::move(std::exchange(group.held, {}), std::back_inserter(group.leaving));
    group.failures.clear();
    group.loaded = false;
    group.completed = 0;
    group.downloadShare = 0.0F;
    group.downloaded = 0.0F;
    group.total = requests.size();
    group.loading = true;
    const std::uint64_t generation = ++group.generation;

    if (requests.empty()) {
        jobs.postToFrame([this, groupName, generation] { completeGroup(groupName, generation); });
        return;
    }

    // Assets whose bytes are not on the device come down first in one request, which takes half of the progress of the group, and then every asset loads.
    std::vector<std::string> missing;
    for (const Request& request : requests) {
        if (!isLocal(request.path) && std::ranges::find(missing, request.path) == missing.end()) {
            missing.push_back(request.path);
        }
    }

    if (missing.empty()) {
        loadGroup(groupName, generation, std::move(requests));
        return;
    }

    group.downloadShare = 0.5F;
    // clang-format off
    acquire(missing, [this, groupName, generation](float fraction) {
        Group& target = groups.at(groupName);
        if (target.generation == generation) {
            target.downloaded = fraction;
            reportGroupProgress(target);
        }
    }, [this, owner = lifetime.getLifetime(), groupName, generation, requests = std::move(requests)](const core::Result<void>& brought) mutable {
        if (owner.isEnded() || groups.at(groupName).generation != generation) {
            return;
        }

        Group& target = groups.at(groupName);
        target.downloaded = 1.0F;
        if (!brought.isOk()) {
            const LoadError error(LoadError::Problem::Download, brought.getFailure().message);
            std::erase_if(requests, [this, &target, &error](const Request& request) {
                if (isLocal(request.path)) {
                    return false;
                }

                target.failures.push_back({.type = request.type, .path = request.path, .error = error});
                ++target.completed;
                return true;
            });
        }

        if (requests.empty()) {
            completeGroup(groupName, generation);
            return;
        }

        loadGroup(groupName, generation, std::move(requests));
    });
    // clang-format on
}

void Manager::loadGroup(const std::string& groupName, std::uint64_t generation, std::vector<Request> requests) {
    for (Request& request : requests) {
        const std::string type = request.type;
        const std::string path = request.path;
        // clang-format off
        const auto arrive = [this, groupName, generation, type, path](const Loaded& asset) {
            Group& target = groups.at(groupName);
            if (target.generation != generation) {
                return;
            }

            if (asset.isOk()) {
                target.held.push_back(asset.getValue());
            } else {
                target.failures.push_back({.type = type, .path = path, .error = asset.getFailure()});
            }

            ++target.completed;
            const bool complete = target.completed == target.total;
            core::FailureList failures;
            failures.attempt([&] { reportGroupProgress(target); });

            if (complete) {
                failures.attempt([&] { completeGroup(groupName, generation); });
            }

            failures.raise();
        };
        const auto isLoading = [this, groupName, generation] { return groups.at(groupName).generation == generation; };
        // clang-format on

        // A type may leave while the files of its assets come down.
        try {
            startLoad(std::move(request), {.done = arrive, .isWanted = isLoading});
        } catch (const LoadError& failure) {
            arrive(failure);
        }
    }
}

// The download of the assets that are not on the device takes its share first, and the finished assets the rest.
float Manager::getProgress(const Group& group) noexcept {
    if (group.loaded) {
        return 1.0F;
    }

    const float loaded = group.total == 0 ? 0.0F : static_cast<float>(group.completed) / static_cast<float>(group.total);
    return group.downloadShare * group.downloaded + (1.0F - group.downloadShare) * loaded;
}

void Manager::reportGroupProgress(Group& group) const {
    const float fraction = getProgress(group);
    const std::vector<GroupProgress> listeners = group.progressListeners;
    core::FailureList failures;
    for (const GroupProgress& listener : listeners) {
        failures.attempt([&] { listener(fraction); });
    }

    failures.raise();
}

void Manager::completeGroup(const std::string& name, std::uint64_t generation) {
    Group& group = groups.at(name);
    if (group.generation != generation) {
        return;
    }

    group.loading = false;
    group.loaded = true;
    group.leaving.clear();
    group.progressListeners.clear();
    const std::vector<GroupCompletion> listeners = std::exchange(group.completionListeners, {});
    const std::vector<GroupFailure> failed = group.failures;
    core::FailureList failures;
    for (const GroupCompletion& listener : listeners) {
        failures.attempt([&] { listener(failed); });
    }

    failures.raise();
}

void Manager::unloadGroup(std::string_view name) {
    const auto found = groups.find(std::string(name));
    if (found == groups.end()) {
        throw std::invalid_argument("The asset group \"" + std::string(name) + "\" is not defined.");
    }

    Group& group = found->second;
    std::vector<GroupCompletion> waiting = std::exchange(group.completionListeners, {});
    group.held.clear();
    group.leaving.clear();
    group.failures.clear();
    group.progressListeners.clear();
    group.completed = 0;
    group.downloadShare = 0.0F;
    group.downloaded = 0.0F;
    group.loading = false;
    group.loaded = false;
    ++group.generation;

    // Preloads that still wait for the group complete on a later frame, with the one failure that the group unloaded first.
    if (!waiting.empty()) {
        // clang-format off
        const LoadError unloaded(LoadError::Problem::Cancelled, "The asset group \"" + std::string(name) + "\" was unloaded before it finished loading.");
        jobs.postToFrame([waiting = std::move(waiting), failed = std::vector<GroupFailure>{{.type = {}, .path = {}, .error = unloaded}}] {
            core::FailureList failures;
            for (const GroupCompletion& listener : waiting) {
                failures.attempt([&] { listener(failed); });
            }

            failures.raise();
        });
        // clang-format on
    }
}

float Manager::getGroupProgress(std::string_view name) const {
    const auto found = groups.find(std::string(name));
    if (found == groups.end()) {
        throw std::invalid_argument("The asset group \"" + std::string(name) + "\" is not defined.");
    }

    return getProgress(found->second);
}

bool Manager::isGroupLoaded(std::string_view name) const {
    const auto found = groups.find(std::string(name));
    return found != groups.end() && found->second.loaded;
}

std::vector<std::string> Manager::getGroups() const {
    std::vector<std::string> names;
    names.reserve(groups.size());
    for (const auto& [name, group] : groups) {
        names.push_back(name);
    }

    std::sort(names.begin(), names.end());
    return names;
}

std::size_t Manager::getCachedCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(cache.begin(), cache.end(), [](const auto& entry) { return !entry.second.asset.expired(); }));
}

std::size_t Manager::getPendingCount() const noexcept {
    return pending.size();
}

std::size_t Manager::releaseUnused() {
    for (const std::string& key : std::exchange(keptKeys, {})) {
        if (const auto found = cache.find(key); found != cache.end()) {
            found->second.kept.reset();
        }
    }

    return static_cast<std::size_t>(std::erase_if(cache, [](const auto& entry) { return entry.second.asset.expired(); }));
}

bool Manager::finalizePending() {
    releases->drain();
    releaseKept();
    resumeParked();
    resumeReadings();
    const Deadline deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(uploadBudget);
    bool finished = false;
    do {
        if (uploads.empty()) {
            return finished;
        }

        Upload upload = std::move(uploads.front());
        uploads.pop_front();
        if (!isWanted(upload.key)) {
            pending.erase(upload.key);
            continue;
        }

        // A synchronous load may have cached the asset while this one decoded, and every load of an asset shares that one object, while an asset from memory or one that restores another stays out of the cache and its events.
        const bool cached = !upload.request->isApart();
        const std::string key = cached ? assetKey(*upload.request, upload.source->type) : std::string();
        std::shared_ptr<void> asset = cached ? findCached(key) : nullptr;
        if (!asset && readAgain(upload)) {
            continue;
        }

        if (asset) {
            // A load whose guards refused the file fails whichever load ended first, and any other failure gives way to the asset that is there.
            const bool refused = upload.error && upload.error->getProblem() == LoadError::Problem::Unreadable && cache.at(key).options != upload.request->options;
            if (!refused) {
                upload.error.reset();
            }
        } else if (!upload.error) {
            try {
                const Request& request = *upload.request;
                const Recording recording(recordings, upload.uses);
                if (!upload.source->isConnected()) {
                    throw LoadError(LoadError::Problem::TypeRemoved, "The asset type \"" + request.type + "\" was removed before the asset \"" + request.path + "\" finished loading. Load it again once a plugin adds the type.");
                }

                // An asset whose steps outlast the budget keeps its place at the front of the queue and goes on in the next frame.
                if (!advanceUpload(upload.decoded, request, upload.source->type, deadline)) {
                    upload.begun = true;
                    uploads.push_front(std::move(upload));
                    return finished;
                }

                asset = finalize(std::move(upload.decoded), request, upload.source->type);
                if (cached) {
                    upload.uses.files = listCompanions(request);
                    asset = track(std::move(asset), request, upload.source->type);
                    addCached(key, {.asset = asset, .type = request.type, .path = request.path, .options = request.options, .uses = std::move(upload.uses), .restores = upload.source->type.restore != nullptr}, asset);
                }
            } catch (const LoadError& failure) {
                upload.error = failure;
            }
        }

        finish(upload.key, upload.error ? Loaded(*upload.error) : Loaded(std::move(asset)));
        finished = true;
    } while (std::chrono::steady_clock::now() < deadline);

    return finished;
}

void Manager::setUploadBudget(double seconds) {
    if (std::isnan(seconds) || seconds < 0.0) {
        throw std::invalid_argument("The upload budget must be a number of seconds from 0.");
    }

    uploadBudget = seconds;
}

void Manager::cancelAll() noexcept {
    uploads.clear();
    pending.clear();
    parked.clear();
    parkedReadings.clear();
    restoring.clear();
    static_cast<void>(releaseUnused());
    releases->drain(true);

    for (auto& [name, group] : groups) {
        group.progressListeners.clear();
        group.completionListeners.clear();
        group.loading = false;
        ++group.generation;
    }
}

} // namespace haylen::assets
