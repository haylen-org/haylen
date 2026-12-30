#include "haylen/core/AppConfig.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "content/format/Manifest.hpp"
#include "core/AppIdentifier.hpp"
#include "core/EnvironmentText.hpp"
#include "haylen/assets/GroupManifest.hpp"
#include "haylen/core/Applications.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/localization/LanguageTag.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::core {

const std::array<std::string_view, 36> AppConfig::kKeys{"name", "identifier", "version", "build", "description", "company", "copyright", "website", "window", "design", "orientation", "fixedRate", "maxFrameTime", "maxFixedSteps", "clearColor", "splash", "lifecycle", "audio", "input", "ui", "accessibility", "debug", "content", "localization", "native", "engine", "plugins", "category", "kind", "cpp", "platforms", "profiles", "textures", "models", "xr", "icon"};

content::Delivery AppConfig::Content::getDelivery(std::string_view path) const noexcept {
    for (const Rule& rule : delivery) {
        if (io::Path::matches(rule.match, path)) {
            return rule.mode;
        }
    }

    return content::Delivery::Required;
}

std::string_view AppConfig::Content::getPack(std::string_view path) const noexcept {
    for (const Rule& rule : delivery) {
        if (io::Path::matches(rule.match, path)) {
            return rule.pack;
        }
    }

    return {};
}

// A server of content is reached over HTTPS, or over plain HTTP only on this machine, which serves releases while they are tested.
bool AppConfig::isServerAddress(std::string_view url) noexcept {
    if (!url.ends_with('/')) {
        return false;
    }

    if (url.starts_with("https://") && url.size() > 9) {
        return true;
    }

    for (const std::string_view local : {"http://localhost", "http://127.0.0.1", "http://[::1]"}) {
        if (url.starts_with(local) && (url.size() == local.size() || url[local.size()] == ':' || url[local.size()] == '/')) {
            return true;
        }
    }

    return false;
}

template <typename Value> void AppConfig::readPositive(const JsonReader& section, std::string_view key, Value& target) {
    const std::optional<JsonReader> found = section.find(key);
    if (!found) {
        return;
    }

    const Value value = found->read<Value>();
    if (value <= Value{0}) {
        found->fail(std::is_integral_v<Value> ? "a whole number of at least 1" : "a number above 0");
    }

    target = value;
}

std::optional<JsonReader> AppConfig::findChosen(const JsonReader& section, std::string_view key) {
    std::optional<JsonReader> found = section.find(key);
    return found && !found->getValue().is_null() ? found : std::nullopt;
}

void AppConfig::readNonNegative(const JsonReader& section, std::string_view key, float& target) {
    const std::optional<JsonReader> found = section.find(key);
    if (!found) {
        return;
    }

    const float value = found->readFloat();
    if (value < 0.0F) {
        found->fail("a number of at least 0");
    }

    target = value;
}

std::vector<std::string> AppConfig::readNames(const JsonReader& list, std::string_view needs) {
    list.requireList();

    std::vector<std::string> names;
    for (std::size_t index = 0; index < list.size(); ++index) {
        const JsonReader entry = list.item(index);
        std::string name = entry.readText();
        if (name.empty()) {
            entry.fail(needs);
        }

        names.push_back(std::move(name));
    }

    return names;
}

// A tag that `haylen.json` leaves out stays empty, and any other comes back in its canonical form.
std::string AppConfig::readLanguageTag(const JsonReader& section, std::string_view key) {
    const std::optional<JsonReader> found = section.find(key);
    if (!found) {
        return {};
    }

    const std::string tag = found->readText();
    std::optional<std::string> canonical = localization::LanguageTag::parse(tag);
    if (!canonical) {
        throw std::invalid_argument("The \"localization." + std::string(key) + "\" value \"" + tag + "\" in \"haylen.json\" is no language tag. Write a language such as \"en\", \"pt-BR\" or \"pt_BR\".");
    }

    return std::move(*canonical);
}

// The fallback names a file of the folder, which the localization plugin checks once it loaded the folder.
void AppConfig::readLocalization(const JsonReader& section, AppConfig& config) {
    section.requireObject({"folder", "fallback", "language"});
    Localization& localization = config.localization;
    if (const std::optional<JsonReader> folder = section.find("folder")) {
        localization.folder = io::Path::normalize(folder->readText());
    }

    localization.fallback = readLanguageTag(section, "fallback");
    localization.language = readLanguageTag(section, "language");

    if (!localization.fallback.empty() && localization.folder.empty()) {
        throw std::invalid_argument("The \"localization.fallback\" of \"haylen.json\" needs a \"localization.folder\" that holds its language file.");
    }
}

AppConfig::Content::Updates AppConfig::readUpdates(const JsonReader& section) {
    section.requireObject({"baseUrl", "channel", "enabled"});
    Content::Updates updates;
    section.readInto("baseUrl", updates.baseUrl);
    section.readInto("channel", updates.channel);
    section.readInto("enabled", updates.enabled);

    if (!isServerAddress(updates.baseUrl)) {
        throw std::invalid_argument("The \"content.updates.baseUrl\" in \"haylen.json\" must be an \"https\" address that ends with a slash, such as \"https://cdn.example.com/my-game/\", or an \"http\" address of this machine, not \"" + updates.baseUrl + "\".");
    }

    if (!content::Manifest::isValidName(updates.channel)) {
        throw std::invalid_argument("The \"content.updates.channel\" in \"haylen.json\" must have at most 64 lowercase letters, digits, dashes and dots, not \"" + updates.channel + "\".");
    }

    return updates;
}

AppConfig::Content::Rule AppConfig::readDeliveryRule(const JsonReader& section, std::string_view groups) {
    section.requireObject({"match", "group", "mode", "pack"});
    Content::Rule rule;
    section.readInto("match", rule.match);
    section.readInto("group", rule.group);
    section.readInto("mode", rule.mode);
    section.readInto("pack", rule.pack);

    const bool matches = section.find("match").has_value();
    const bool grouped = section.find("group").has_value();
    if (matches == grouped) {
        throw std::invalid_argument("A rule of \"content.delivery\" in \"haylen.json\" needs either a \"match\" pattern or the name of a preload \"group\".");
    }

    if (grouped && groups.empty()) {
        throw std::invalid_argument("A rule of \"content.delivery\" in \"haylen.json\" names the group \"" + rule.group + "\", so \"content.groups\" must name the group manifest that defines it.");
    }

    const bool packed = section.find("pack").has_value();
    if (section.find("mode").has_value() == packed) {
        throw std::invalid_argument("A rule of \"content.delivery\" in \"haylen.json\" needs either a \"mode\" or a \"pack\", since a store delivers a pack on its own.");
    }

    if (packed && !content::Manifest::isValidName(rule.pack)) {
        throw std::invalid_argument("The \"pack\" of a rule of \"content.delivery\" in \"haylen.json\" must have at most 64 lowercase letters, digits, dashes and dots, not \"" + rule.pack + "\".");
    }

    if (matches && !isContentPattern(rule.match)) {
        throw std::invalid_argument("A rule of \"content.delivery\" in \"haylen.json\" must match paths relative to the \"content\" folder, such as \"world/asia/**\", not \"" + rule.match + "\".");
    }

    return rule;
}

void AppConfig::readContent(const JsonReader& section, AppConfig& config) {
    section.requireObject({"updates", "delivery", "groups"});
    if (const std::optional<JsonReader> groups = section.find("groups")) {
        config.content.groups = groups->readText();
        if (!isContentPattern(config.content.groups)) {
            throw std::invalid_argument("The \"content.groups\" in \"haylen.json\" must name a file relative to the \"content\" folder, such as \"groups.json\", not \"" + config.content.groups + "\".");
        }
    }

    if (const std::optional<JsonReader> updates = section.find("updates")) {
        config.content.updates = readUpdates(*updates);
    }

    const std::optional<JsonReader> rules = section.find("delivery");
    if (!rules) {
        return;
    }

    rules->requireList();
    for (std::size_t index = 0; index < rules->size(); ++index) {
        config.content.delivery.push_back(readDeliveryRule(rules->item(index), config.content.groups));
    }
}

// An app without a name, with an empty one or with null takes the default name.
std::string AppConfig::readName(const JsonReader& file) {
    const std::optional<JsonReader> found = file.find("name");
    if (!found || found->getValue().is_null()) {
        return std::string(kDefaultName);
    }

    std::string name = found->readText();
    return name.empty() ? std::string(kDefaultName) : name;
}

std::uint32_t AppConfig::readBuild(const JsonReader& file) {
    const std::optional<JsonReader> found = file.find("build");
    if (!found) {
        return 1;
    }

    const std::int64_t number = JsonNumber::toWhole(found->getValue()).value_or(0);
    if (number < 1 || number > kMaxBuild) {
        found->fail("a whole number from 1 to " + std::to_string(kMaxBuild) + " that grows with every upload of the app");
    }

    return static_cast<std::uint32_t>(number);
}

// The identifier names the folders of the app on every platform, so a text of another form would leave the app without storage or without a name for the stores.
void AppConfig::readIdentity(const JsonReader& file, AppConfig& config) {
    if (const std::optional<JsonReader> found = file.find("identifier")) {
        config.identifier = found->readText();
        if (!AppIdentifier::isWellFormed(config.identifier)) {
            found->fail("two or more words of letters, digits and dashes joined by dots, each of which starts with a letter, such as \"com.example.game\"");
        }
    }

    if (const std::optional<JsonReader> found = file.find("version")) {
        config.version = found->readText();
        if (!isVersion(config.version)) {
            found->fail("one to three numbers separated by dots, such as \"1.2.0\"");
        }
    }
}

bool AppConfig::isVersion(std::string_view text) {
    constexpr std::size_t kMaxNumbers = 3;
    std::size_t numbers = 0;
    for (const auto part : std::views::split(text, '.')) {
        const bool digits = !part.empty() && std::ranges::all_of(part, [](char character) { return character >= '0' && character <= '9'; });
        if (!digits) {
            return false;
        }

        ++numbers;
    }

    return numbers >= 1 && numbers <= kMaxNumbers;
}

// The names are the ones of `EnumNames<gpu::Api>`, each once, and the name that means none draws nothing.
std::vector<gpu::Api> AppConfig::readGraphicsApis(const JsonReader& list) {
    list.requireList();

    std::vector<gpu::Api> apis;
    for (std::size_t index = 0; index < list.size(); ++index) {
        const JsonReader entry = list.item(index);
        const auto api = entry.readName<gpu::Api>(gpu::Api::None);
        if (std::ranges::find(apis, api) != apis.end()) {
            throw std::invalid_argument("The \"window.graphicsApis\" of \"haylen.json\" names \"" + std::string(EnumNames<gpu::Api>::name(api)) + "\" twice.");
        }

        apis.push_back(api);
    }

    return apis;
}

void AppConfig::readPlugins(const JsonReader& section, AppConfig& config) {
    section.requireObject();
    for (const auto& [id, entry] : section.getValue().items()) {
        if (!io::Path::isPluginId(id)) {
            throw std::invalid_argument("The plugin id \"" + id + "\" in \"haylen.json\" is not in \"dash-case\", such as \"cloud-analytics\".");
        }

        config.plugins[id] = readPlugin(section.at(id), id);
    }
}

AppConfig::EnginePlugins AppConfig::readEngine(const JsonReader& section) {
    section.requireObject({"add", "remove", "choose"});

    EnginePlugins engine;
    engine.add = readEngineList(section, "add", "haylen.gltf.draco");
    engine.remove = readEngineList(section, "remove", "haylen.video");
    for (const std::string& added : engine.add) {
        if (std::ranges::find(engine.remove, added) != engine.remove.end()) {
            throw std::invalid_argument("The \"engine\" section of \"haylen.json\" names the plugin \"" + added + "\" in \"add\" and in \"remove\". Name it in one of them.");
        }
    }

    const std::optional<JsonReader> choose = section.find("choose");
    if (!choose) {
        return engine;
    }

    choose->requireObject();
    for (const auto& [service, id] : choose->getValue().items()) {
        const JsonReader plugin = choose->at(service);
        std::string chosen = plugin.readText();
        if (chosen.empty()) {
            plugin.fail("the id of the plugin that provides the service");
        }

        engine.choose.emplace(service, std::move(chosen));
    }

    return engine;
}

std::vector<std::string> AppConfig::readEngineList(const JsonReader& section, std::string_view key, std::string_view example) {
    std::vector<std::string> ids;
    const std::optional<JsonReader> list = section.find(key);
    if (!list) {
        return ids;
    }

    for (std::string& id : readNames(*list, std::format("the id of a plugin of the engine, such as \"{}\"", example))) {
        if (std::ranges::find(ids, id) != ids.end()) {
            throw std::invalid_argument(std::format("The \"engine.{}\" list of \"haylen.json\" names the plugin \"{}\" twice. Name it once.", key, id));
        }

        ids.push_back(std::move(id));
    }

    return ids;
}

AppConfig::Plugin AppConfig::readPlugin(const JsonReader& entry, const std::string& id) {
    entry.requireObject({"path", "git", "ref", "archive", "parameters", "settings"});

    Plugin plugin;
    readPluginText(entry, "path", plugin.path);
    readPluginText(entry, "git", plugin.git);
    readPluginText(entry, "ref", plugin.ref);
    readPluginText(entry, "archive", plugin.archive);

    if (!plugin.ref.empty() && plugin.git.empty()) {
        throw std::invalid_argument("The \"ref\" of the plugin \"" + id + "\" in \"haylen.json\" picks a branch, tag or commit of a git repository, so it needs \"git\".");
    }

    if (!plugin.git.empty() && !plugin.archive.empty()) {
        throw std::invalid_argument("The plugin \"" + id + "\" in \"haylen.json\" names a \"git\" repository and an \"archive\". Name the one it comes from.");
    }

    if (const std::optional<JsonReader> parameters = entry.find("parameters")) {
        plugin.parameters = parameters->requireObject().getValue();
    }

    if (const std::optional<JsonReader> settings = entry.find("settings")) {
        plugin.settings = settings->requireObject().getValue();
    }

    return plugin;
}

// The tooling builds the app from `category`, `icon`, `kind`, `cpp`, `platforms`, `profiles`, `textures` and `models`, so the engine checks only their values and types.
void AppConfig::requireToolingSections(const JsonReader& file) {
    if (const std::optional<JsonReader> category = file.find("category")) {
        static_cast<void>(category->readName<Category>());
    }

    if (const std::optional<JsonReader> kind = file.find("kind")) {
        static_cast<void>(readKind(*kind));
    }

    if (const std::optional<JsonReader> icon = file.find("icon"); icon && !icon->getValue().is_string()) {
        icon->requireObject();
    }

    for (const std::string_view key : {"cpp", "textures", "models"}) {
        if (const std::optional<JsonReader> section = file.find(key)) {
            section->requireObject();
        }
    }

    for (const std::string_view key : {"platforms", "profiles"}) {
        const std::optional<JsonReader> sections = file.find(key);
        if (!sections) {
            continue;
        }

        sections->requireObject();
        for (const auto& [name, section] : sections->getValue().items()) {
            sections->at(name).requireObject();
        }
    }
}

void AppConfig::readPluginText(const JsonReader& entry, std::string_view key, std::string& target) {
    const std::optional<JsonReader> found = entry.find(key);
    if (!found) {
        return;
    }

    std::string text = found->readText();
    if (text.empty()) {
        found->fail("a text that is not empty");
    }

    target = std::move(text);
}

bool AppConfig::isContentPattern(std::string_view pattern) noexcept {
    return !pattern.empty() && !pattern.starts_with('/') && pattern.find("..") == std::string_view::npos && pattern.find('\\') == std::string_view::npos;
}

bool AppConfig::Content::hasGroupRules() const noexcept {
    return std::ranges::any_of(delivery, [](const Rule& rule) { return !rule.group.empty() && rule.match.empty(); });
}

// A rule that names a preload group takes its place with a rule for each entry of the group: the path of a file, or every file under a folder.
void AppConfig::Content::expandGroups(const io::Package& package) {
    if (!hasGroupRules()) {
        return;
    }

    const std::string manifest = io::Path::asset(groups);
    if (!package.exists(manifest)) {
        throw std::invalid_argument("The group manifest \"" + manifest + "\" that \"content.groups\" in \"haylen.json\" names is not in the package.");
    }

    const Json document = JsonReader::parse(package.readText(manifest), manifest);
    const std::map<std::string, std::vector<assets::GroupManifest::Entry>> defined = assets::GroupManifest::read(JsonReader(document, manifest));
    std::vector<Rule> expanded;
    for (Rule& rule : delivery) {
        if (rule.group.empty() || !rule.match.empty()) {
            expanded.push_back(std::move(rule));
            continue;
        }

        const auto found = defined.find(rule.group);
        if (found == defined.end()) {
            throw std::invalid_argument("A rule of \"content.delivery\" in \"haylen.json\" names the group \"" + rule.group + "\", which \"" + manifest + "\" does not define.");
        }

        for (const assets::GroupManifest::Entry& entry : found->second) {
            if (!isContentPattern(entry.path)) {
                throw std::invalid_argument("The group \"" + rule.group + "\" of \"" + manifest + "\" has the path \"" + entry.path + "\", which is not relative to the \"content\" folder.");
            }

            expanded.push_back({.match = entry.path.ends_with('/') ? entry.path + "**" : entry.path, .mode = rule.mode, .pack = rule.pack, .group = rule.group});
        }
    }

    delivery = std::move(expanded);
}

AppConfig AppConfig::fromPackage(const io::Package& package, std::span<const std::string_view> pluginSections) {
    return readPackage(package, pluginSections, Sections::Named);
}

AppConfig AppConfig::fromPackageKeepingSections(const io::Package& package) {
    return readPackage(package, {}, Sections::Every);
}

Json AppConfig::readDocument(const io::Package& package) {
    Json document = JsonReader::parse(package.readText(io::Path::kAppConfigFile), io::Path::kAppConfigFile);
    EnvironmentText::settle(document, io::Path::kAppConfigFile);
    return document;
}

AppConfig AppConfig::readPackage(const io::Package& package, std::span<const std::string_view> pluginSections, Sections sections) {
    const Json document = readDocument(package);
    AppConfig config = read(document, pluginSections, sections);

    // A package without an identifier takes the one of its location, which the tooling gives the same folder too, so no two apps share an identifier or their storage however they run.
    if (!document.contains("identifier")) {
        const std::optional<std::string> location = package.getLocation();
        if (!location) {
            throw std::invalid_argument(std::format("The \"haylen.json\" of the package \"{}\" names no \"identifier\", and the package comes from no folder, file or address that could give it one. The tooling writes the identifier into every app that it builds, so this one is damaged. Build the app again with \"haylen app build\", or name \"identifier\" in its \"haylen.json\".", package.getName()));
        }

        config.identifier = AppIdentifier::fromLocation(*location);
    }

    requirePluginManifests(package, config);
    return config;
}

std::map<std::string, AppConfig::Plugin> AppConfig::readPlugins(const io::Package& package) {
    const Json document = readDocument(package);
    const JsonReader file(document, io::Path::kAppConfigFile);
    AppConfig config;
    if (const std::optional<JsonReader> plugins = file.requireObject().find("plugins")) {
        readPlugins(*plugins, config);
    }

    requirePluginManifests(package, config);
    return std::move(config.plugins);
}

AppConfig::EnginePlugins AppConfig::readEnginePlugins(const io::Package& package) {
    const Json document = readDocument(package);
    const JsonReader file(document, io::Path::kAppConfigFile);
    EnginePlugins plugins;
    if (const std::optional<JsonReader> engine = file.requireObject().find("engine")) {
        plugins = readEngine(*engine);
    }

    return plugins;
}

std::string AppConfig::readKind(const io::Package& package) {
    const Json document = readDocument(package);
    const JsonReader file(document, io::Path::kAppConfigFile);
    const std::optional<JsonReader> kind = file.requireObject().find("kind");
    return kind ? readKind(*kind) : std::string(Applications::kLua);
}

// The kind of an app is `lua`, `cpp` or the kind of a language runtime, which only the player knows once the runtimes of the process added theirs.
std::string AppConfig::readKind(const JsonReader& kind) {
    std::string name = kind.readText();
    if (!Applications::isName(name)) {
        kind.fail("\"lua\", \"cpp\" or the kind of a language runtime, a name of lowercase letters and digits that starts with a letter");
    }

    return name;
}

// The sections that the plugins read stay as `haylen.json` wrote them, and every other key is one that the engine reads.
void AppConfig::readKeys(const JsonReader& file, std::span<const std::string_view> pluginSections, Sections sections, AppConfig& config) {
    file.requireObject();
    for (const auto& [key, value] : file.getValue().items()) {
        if (std::ranges::find(kKeys, key) != kKeys.end()) {
            continue;
        }

        if (sections == Sections::Named && std::ranges::find(pluginSections, key) == pluginSections.end()) {
            SimilarName similar(key, kKeys);
            std::ranges::for_each(pluginSections, [&similar](std::string_view section) { similar.offer(section); });
            file.failUnknownKey(key, similar);
        }

        config.sections.emplace(key, value);
    }
}

void AppConfig::requirePluginManifests(const io::Package& package, const AppConfig& config) {
    for (const auto& [id, plugin] : config.plugins) {
        const std::string manifest = io::Path::plugin(id, io::Path::kPluginManifestFile);
        if (package.exists(manifest)) {
            continue;
        }

        // The package holds a referenced plugin only when the tooling staged it, so a folder that the player runs directly lacks it.
        if (!plugin.path.empty() || !plugin.git.empty() || !plugin.archive.empty()) {
            throw std::invalid_argument("The plugin \"" + id + "\" in \"haylen.json\" comes from a \"path\", a \"git\" repository or an \"archive\", so the package has no \"" + manifest + "\". Run the app with \"haylen app run\", which places every plugin in the package wherever it comes from.");
        }

        throw std::invalid_argument("The plugin \"" + id + "\" in \"haylen.json\" has no \"" + manifest + "\" in the package.");
    }
}

void AppConfig::readWindow(const JsonReader& section, AppConfig& config) {
    section.requireObject({"title", "width", "height", "fullscreen", "maxPixelDensity", "resizable", "vsync", "frameRate", "framePacing", "sampleCount", "depthStencil", "decorated", "transparent", "alwaysOnTop", "showInTaskbar", "focusable", "mousePassthrough", "keepScreenOn", "raiseOnLink", "position", "statusBar", "navigationBar", "statusBarColor", "systemGestures", "redraw", "dynamicRange", "colorSpace", "externalDisplays", "graphicsApis", "adapter"});
    section.readInto("title", config.window.title);
    readPositive(section, "width", config.window.width);
    readPositive(section, "height", config.window.height);
    section.readInto("fullscreen", config.window.fullscreen);
    if (const std::optional<JsonReader> cap = findChosen(section, "maxPixelDensity")) {
        config.window.maxPixelDensity = cap->readFloat();
        if (*config.window.maxPixelDensity <= 0.0F) {
            cap->fail("a number of framebuffer pixels above 0 in each point, or to be left out for every pixel of the display");
        }
    }

    section.readInto("resizable", config.window.resizable);
    section.readInto("vsync", config.window.vsync);
    section.readInto("framePacing", config.window.framePacing);
    readPositive(section, "sampleCount", config.window.sampleCount);
    section.readInto("depthStencil", config.window.depthStencil);
    section.readInto("decorated", config.window.decorated);
    section.readInto("transparent", config.window.transparent);
    section.readInto("alwaysOnTop", config.window.alwaysOnTop);
    section.readInto("showInTaskbar", config.window.showInTaskbar);
    section.readInto("focusable", config.window.focusable);
    section.readInto("keepScreenOn", config.window.keepScreenOn);
    section.readInto("raiseOnLink", config.window.raiseOnLink);
    section.readInto("statusBar", config.window.statusBar);
    section.readInto("navigationBar", config.window.navigationBar);
    section.readInto("systemGestures", config.window.systemGestures);
    section.readInto("redraw", config.window.redraw);
    section.readInto("dynamicRange", config.window.dynamicRange);
    section.readInto("colorSpace", config.window.colorSpace);
    section.readInto("externalDisplays", config.window.externalDisplays);
    section.readInto("adapter", config.window.adapter);

    if (const std::optional<JsonReader> frameRate = findChosen(section, "frameRate")) {
        config.window.frameRate = frameRate->read<int>();
        if (*config.window.frameRate < 1 || *config.window.frameRate > platform::Window::kMaxFrameRate) {
            frameRate->fail("a whole number of frames per second from 1 to " + std::to_string(platform::Window::kMaxFrameRate) + ", or to be left out for every refresh of the display");
        }
    }

    if (const std::optional<JsonReader> passthrough = section.find("mousePassthrough")) {
        config.window.mousePassthrough = passthrough->read<platform::Window::Passthrough>();
        if (config.window.mousePassthrough == platform::Window::Passthrough::Regions) {
            passthrough->fail("\"off\" or \"whole\", since the app names its regions while it runs");
        }
    }

    if (const std::optional<JsonReader> color = section.find("statusBarColor")) {
        config.window.statusBarColor = color->readColor();
    }

    if (const std::optional<JsonReader> apis = section.find("graphicsApis")) {
        config.window.graphicsApis = readGraphicsApis(*apis);
    }

    if (const std::optional<JsonReader> position = section.find("position")) {
        config.window.position = platform::WindowPlacement::fromJson(*position);
    }
}

void AppConfig::readDesign(const JsonReader& section, AppConfig& config) {
    section.requireObject({"width", "height", "scaling"});
    readPositive(section, "width", config.designSize.x);
    readPositive(section, "height", config.designSize.y);
    section.readInto("scaling", config.scaling);
}

// The fixed steps of the frame clock, and how much time one frame may catch up.
void AppConfig::readFrames(const JsonReader& file, AppConfig& config) {
    readPositive(file, "fixedRate", config.fixedRate);
    readPositive(file, "maxFrameTime", config.maxFrameTime);

    if (const std::optional<JsonReader> steps = file.find("maxFixedSteps")) {
        config.maxFixedSteps = steps->read<std::uint32_t>();
        if (config.maxFixedSteps < 1 || config.maxFixedSteps > FrameClock::kMaxFixedSteps) {
            steps->fail("a whole number of fixed steps in a frame from 1 to " + std::to_string(FrameClock::kMaxFixedSteps));
        }
    }
}

void AppConfig::readSplash(const JsonReader& section, AppConfig& config) {
    section.requireObject({"logo", "background", "darkBackground", "duration", "fadeOut"});
    section.readInto("logo", config.splash.logo);
    section.readInto("background", config.splash.background);

    if (const std::optional<JsonReader> dark = section.find("darkBackground")) {
        config.splash.darkBackground = dark->readColor();
    }

    readNonNegative(section, "duration", config.splash.duration);
    readNonNegative(section, "fadeOut", config.splash.fadeOut);
}

void AppConfig::readLifecycle(const JsonReader& section, AppConfig& config) {
    section.requireObject({"halt", "muteOnFocusLoss"});
    section.readInto("halt", config.lifecycle.halt);
    section.readInto("muteOnFocusLoss", config.lifecycle.muteOnFocusLoss);
}

void AppConfig::readChannels(const JsonReader& section, AppConfig& config) {
    const std::optional<JsonReader> value = section.find("channels");
    if (!value) {
        return;
    }

    const std::string name = value->readText();
    if (name == kAutoChannels) {
        config.audioOutput.channels.reset();
        return;
    }

    if (const std::optional<audio::ChannelLayout::Kind> kind = core::EnumNames<audio::ChannelLayout::Kind>::fromName(name)) {
        config.audioOutput.channels = *kind;
        return;
    }

    std::string choices = "\"" + std::string(kAutoChannels) + "\"";
    constexpr auto& kNames = core::EnumNames<audio::ChannelLayout::Kind>::kNames;
    for (std::size_t index = 0; index < kNames.size(); ++index) {
        choices += (index + 1 == kNames.size() ? " or \"" : ", \"") + std::string(kNames[index].first) + "\"";
    }

    value->fail(choices);
}

void AppConfig::readAudio(const JsonReader& section, AppConfig& config) {
    section.requireObject({"session", "mixWithOthers", "latency", "limiter", "channels"});
    section.readInto("latency", config.audioOutput.latency);
    section.readInto("limiter", config.audioOutput.limiter);
    readChannels(section, config);
    section.readInto("session", config.audioSession.category);
    section.readInto("mixWithOthers", config.audioSession.mixWithOthers);

    if (config.audioSession.mixWithOthers && config.audioSession.category != audio::Session::Category::Playback) {
        throw std::invalid_argument("The \"audio.mixWithOthers\" option in \"haylen.json\" needs the \"session\" value \"playback\".");
    }
}

void AppConfig::readInput(const JsonReader& section, AppConfig& config) {
    section.requireObject({"mouseAsTouch", "touchAsMouse", "touchResampling", "scrollSpeed", "returnHold"});
    section.readInto("mouseAsTouch", config.input.mouseAsTouch);
    section.readInto("touchAsMouse", config.input.touchAsMouse);
    section.readInto("touchResampling", config.input.touchResampling);
    readPositive(section, "scrollSpeed", config.input.scrollSpeed);

    if (const std::optional<JsonReader> returnHold = section.find("returnHold")) {
        readReturnHold(*returnHold, config);
    }
}

void AppConfig::readReturnHold(const JsonReader& section, AppConfig& config) {
    section.requireObject({"escape", "playPause", "gamepad", "fingers", "back"});
    readChoice(section, "escape", config.input.returnHold.escape);
    readChoice(section, "playPause", config.input.returnHold.playPause);
    readChoice(section, "gamepad", config.input.returnHold.gamepad);
    readChoice(section, "fingers", config.input.returnHold.fingers);
    readChoice(section, "back", config.input.returnHold.back);
}

void AppConfig::readChoice(const JsonReader& section, std::string_view key, std::optional<bool>& target) {
    if (const std::optional<JsonReader> found = section.find(key)) {
        target = found->readBool();
    }
}

// Only the gestures that the app chose appear, since the others follow the launcher.
Json AppConfig::getReturnHoldJson() const {
    Json json = Json::object();
    const std::array<std::pair<std::string_view, const std::optional<bool>*>, 5> choices{{{"escape", &input.returnHold.escape}, {"playPause", &input.returnHold.playPause}, {"gamepad", &input.returnHold.gamepad}, {"fingers", &input.returnHold.fingers}, {"back", &input.returnHold.back}}};
    for (const auto& [key, choice] : choices) {
        if (choice->has_value()) {
            json[std::string(key)] = **choice;
        }
    }

    return json;
}

void AppConfig::readUi(const JsonReader& section, AppConfig& config) {
    section.requireObject({"scaleMode", "scale"});
    section.readInto("scaleMode", config.uiScaling.mode);

    if (const std::optional<JsonReader> scale = section.find("scale")) {
        config.uiScaling.factor = scale->readFloat();
        if (config.uiScaling.factor < ui::Scaling::kMinFactor || config.uiScaling.factor > ui::Scaling::kMaxFactor) {
            scale->fail(std::format("a number from {} to {}", ui::Scaling::kMinFactor, ui::Scaling::kMaxFactor));
        }
    }
}

void AppConfig::readAccessibility(const JsonReader& section, AppConfig& config) {
    section.requireObject({"outputMirror"});
    section.readInto("outputMirror", config.accessibility.outputMirror);
}

// The tooling declares the sessions of `modes` in the projects of the targets, so the engine reads only how it reaches the runtime of the system.
void AppConfig::readXr(const JsonReader& section, AppConfig& config) {
    section.requireObject({"modes", "openXr", "openXrExtensions"});
    section.readInto("openXr", config.xr.openXr);
    if (const std::optional<JsonReader> extensions = section.find("openXrExtensions")) {
        config.xr.openXrExtensions = readNames(*extensions, "the name of an extension of OpenXR, such as \"XR_FB_passthrough\"");
    }
}

void AppConfig::readDebug(const JsonReader& section, AppConfig& config) {
    section.requireObject({"stats", "statsItems", "drawings", "objectEvents", "console", "safeArea", "fold", "showSafeArea", "xrSimulator"});
    section.readInto("stats", config.debug.stats);
    section.readInto("objectEvents", config.debug.objectEvents);
    section.readInto("console", config.debug.console);
    section.readInto("showSafeArea", config.debug.showSafeArea);
    section.readInto("xrSimulator", config.debug.xrSimulator);

    if (const std::optional<JsonReader> items = section.find("statsItems")) {
        config.debug.statsItems = readNames(*items, "the name of a line of the statistics, such as \"frameRate\", or of a monitor");
    }

    if (const std::optional<JsonReader> drawings = section.find("drawings")) {
        config.debug.drawings = readNames(*drawings, "the name of a debug drawing");
    }

    if (const std::optional<JsonReader> safeArea = section.find("safeArea")) {
        try {
            config.debug.safeArea = platform::SafeAreaSimulation::fromJson(safeArea->getValue());
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::string("The \"debug.safeArea\" in \"haylen.json\" is invalid. ") + error.what());
        }
    }

    if (const std::optional<JsonReader> fold = section.find("fold")) {
        try {
            config.debug.fold = platform::FoldSimulation::fromJson(fold->getValue());
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::string("The \"debug.fold\" in \"haylen.json\" is invalid. ") + error.what());
        }
    }
}

AppConfig AppConfig::fromJson(const Json& document, std::span<const std::string_view> pluginSections) {
    return read(document, pluginSections, Sections::Named);
}

AppConfig AppConfig::fromJsonKeepingSections(const Json& document) {
    return read(document, {}, Sections::Every);
}

AppConfig AppConfig::read(const Json& document, std::span<const std::string_view> pluginSections, Sections sections) {
    const JsonReader file(document, io::Path::kAppConfigFile);
    AppConfig config;
    readKeys(file, pluginSections, sections, config);
    config.name = readName(file);
    readIdentity(file, config);
    config.build = readBuild(file);

    config.description = config.name;
    config.company = config.name;
    config.window.title = config.name;
    file.readInto("description", config.description);
    file.readInto("company", config.company);
    config.copyright = "Copyright \xC2\xA9 " + config.company;
    file.readInto("copyright", config.copyright);
    file.readInto("website", config.website);

    if (const std::optional<JsonReader> section = file.find("window")) {
        readWindow(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("design")) {
        readDesign(*section, config);
    }

    file.readInto("orientation", config.orientation);
    readFrames(file, config);

    if (config.window.transparent) {
        config.clearColor = math::Color::transparent();
    }

    file.readInto("clearColor", config.clearColor);
    config.splash.background = config.clearColor;
    if (const std::optional<JsonReader> section = file.find("splash")) {
        readSplash(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("lifecycle")) {
        readLifecycle(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("audio")) {
        readAudio(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("input")) {
        readInput(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("ui")) {
        readUi(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("accessibility")) {
        readAccessibility(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("debug")) {
        readDebug(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("xr")) {
        readXr(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("native")) {
        config.native = section->requireObject().getValue();
    }

    if (const std::optional<JsonReader> section = file.find("engine")) {
        config.engine = readEngine(*section);
    }

    if (const std::optional<JsonReader> section = file.find("plugins")) {
        readPlugins(*section, config);
    }

    requireToolingSections(file);

    if (const std::optional<JsonReader> section = file.find("content")) {
        readContent(*section, config);
    }

    if (const std::optional<JsonReader> section = file.find("localization")) {
        readLocalization(*section, config);
    }

    return config;
}

Json AppConfig::toJson() const {
    Json debugJson = {{"stats", core::EnumNames<debug::StatsDisplay::Mode>::name(debug.stats)}, {"statsItems", debug.statsItems}, {"drawings", debug.drawings}, {"objectEvents", debug.objectEvents}, {"console", debug.console}, {"showSafeArea", debug.showSafeArea}, {"xrSimulator", debug.xrSimulator}};
    if (debug.safeArea) {
        debugJson["safeArea"] = debug.safeArea->toJson();
    }

    if (debug.fold) {
        debugJson["fold"] = debug.fold->toJson();
    }

    Json splashJson = {{"logo", splash.logo}, {"background", splash.background.toHex()}, {"duration", JsonNumber::fromFloat(splash.duration)}, {"fadeOut", JsonNumber::fromFloat(splash.fadeOut)}};
    if (splash.darkBackground) {
        splashJson["darkBackground"] = splash.darkBackground->toHex();
    }

    Json windowJson = {{"title", window.title}, {"width", window.width}, {"height", window.height}, {"fullscreen", window.fullscreen}, {"resizable", window.resizable}, {"vsync", window.vsync}, {"framePacing", window.framePacing}, {"sampleCount", window.sampleCount}, {"depthStencil", window.depthStencil}, {"decorated", window.decorated}, {"transparent", window.transparent}, {"alwaysOnTop", window.alwaysOnTop}, {"showInTaskbar", window.showInTaskbar}, {"focusable", window.focusable}, {"mousePassthrough", core::EnumNames<platform::Window::Passthrough>::name(window.mousePassthrough)}, {"keepScreenOn", window.keepScreenOn}, {"raiseOnLink", window.raiseOnLink}, {"externalDisplays", window.externalDisplays}, {"adapter", core::EnumNames<gpu::DeviceOptions::Adapter>::name(window.adapter)}};
    windowJson["statusBar"] = core::EnumNames<platform::Window::StatusBar>::name(window.statusBar);
    windowJson["navigationBar"] = window.navigationBar;
    windowJson["systemGestures"] = core::EnumNames<platform::Window::SystemGestures>::name(window.systemGestures);
    windowJson["redraw"] = core::EnumNames<platform::Window::Redraw>::name(window.redraw);
    windowJson["dynamicRange"] = core::EnumNames<platform::Window::DynamicRange>::name(window.dynamicRange);
    windowJson["colorSpace"] = core::EnumNames<platform::Window::ColorSpace>::name(window.colorSpace);

    if (window.maxPixelDensity) {
        windowJson["maxPixelDensity"] = JsonNumber::fromFloat(*window.maxPixelDensity);
    }

    if (window.frameRate) {
        windowJson["frameRate"] = *window.frameRate;
    }

    if (window.statusBarColor) {
        windowJson["statusBarColor"] = window.statusBarColor->toHex();
    }

    if (window.position) {
        windowJson["position"] = window.position->toJson();
    }

    windowJson["graphicsApis"] = Json::array();

    for (const gpu::Api api : window.graphicsApis) {
        windowJson["graphicsApis"].push_back(EnumNames<gpu::Api>::name(api));
    }

    // A rule that names a group keeps the name until `Content::expandGroups` replaces it with the patterns of the group.
    Json contentJson = {{"delivery", Json::array()}};
    for (const Content::Rule& rule : content.delivery) {
        Json written = rule.match.empty() ? Json{{"group", rule.group}} : Json{{"match", rule.match}};
        if (rule.pack.empty()) {
            written["mode"] = core::EnumNames<content::Delivery>::name(rule.mode);
        } else {
            written["pack"] = rule.pack;
        }

        contentJson["delivery"].push_back(std::move(written));
    }

    if (!content.groups.empty()) {
        contentJson["groups"] = content.groups;
    }

    if (content.updates) {
        contentJson["updates"] = {{"baseUrl", content.updates->baseUrl}, {"channel", content.updates->channel}, {"enabled", content.updates->enabled}};
    }

    Json pluginsJson = Json::object();
    for (const auto& [id, plugin] : plugins) {
        Json written = {{"parameters", plugin.parameters}};
        if (!plugin.settings.is_null()) {
            written["settings"] = plugin.settings;
        }

        if (!plugin.path.empty()) {
            written["path"] = plugin.path;
        }

        if (!plugin.git.empty()) {
            written["git"] = plugin.git;
        }

        if (!plugin.ref.empty()) {
            written["ref"] = plugin.ref;
        }

        if (!plugin.archive.empty()) {
            written["archive"] = plugin.archive;
        }

        pluginsJson[id] = std::move(written);
    }

    Json engineJson = {{"add", engine.add}, {"remove", engine.remove}, {"choose", Json::object()}};
    for (const auto& [service, id] : engine.choose) {
        engineJson["choose"][service] = id;
    }

    Json localizationJson = Json::object();
    if (!localization.folder.empty()) {
        localizationJson["folder"] = localization.folder;
    }

    if (!localization.fallback.empty()) {
        localizationJson["fallback"] = localization.fallback;
    }

    if (!localization.language.empty()) {
        localizationJson["language"] = localization.language;
    }

    Json document{
        {"name", name}, {"version", version}, {"build", build}, {"description", description}, {"company", company}, {"copyright", copyright}, {"website", website}, {"window", windowJson}, {"design", {{"width", JsonNumber::fromFloat(designSize.x)}, {"height", JsonNumber::fromFloat(designSize.y)}, {"scaling", core::EnumNames<viewport::ScalingPolicy>::name(scaling)}}}, {"orientation", core::EnumNames<platform::Orientation>::name(orientation)}, {"fixedRate", fixedRate}, {"maxFrameTime", maxFrameTime}, {"maxFixedSteps", maxFixedSteps}, {"clearColor", clearColor.toHex()}, {"splash", splashJson}, {"lifecycle", {{"halt", core::EnumNames<Lifecycle::Halt>::name(lifecycle.halt)}, {"muteOnFocusLoss", lifecycle.muteOnFocusLoss}}}, {"audio", {{"session", core::EnumNames<audio::Session::Category>::name(audioSession.category)}, {"mixWithOthers", audioSession.mixWithOthers}, {"latency", core::EnumNames<audio::OutputSettings::Latency>::name(audioOutput.latency)}, {"limiter", audioOutput.limiter}, {"channels", audioOutput.channels ? core::EnumNames<audio::ChannelLayout::Kind>::name(*audioOutput.channels) : std::string_view(kAutoChannels)}}}, {"input", {{"mouseAsTouch", input.mouseAsTouch}, {"touchAsMouse", input.touchAsMouse}, {"touchResampling", input.touchResampling}, {"scrollSpeed", JsonNumber::fromFloat(input.scrollSpeed)}, {"returnHold", getReturnHoldJson()}}}, {"ui", {{"scaleMode", std::string(core::EnumNames<ui::Scaling::Mode>::name(uiScaling.mode))}, {"scale", JsonNumber::fromFloat(uiScaling.factor)}}}, {"accessibility", {{"outputMirror", accessibility.outputMirror}}}, {"debug", debugJson}, {"content", contentJson}, {"localization", localizationJson}, {"native", native}, {"engine", engineJson}, {"plugins", pluginsJson},
    };
    document["xr"] = {{"openXr", xr.openXr}, {"openXrExtensions", xr.openXrExtensions}};

    // A configuration that no package gave may have no identifier, and an empty one is no value of the key.
    if (!identifier.empty()) {
        document["identifier"] = identifier;
    }

    for (const auto& [section, value] : sections) {
        document[section] = value;
    }

    return document;
}

} // namespace haylen::core
