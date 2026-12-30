#include "support/ContentAppFixture.hpp"

#include <string_view>
#include <utility>

#include "content/ChannelPublisher.hpp"
#include "content/FolderStoreFiles.hpp"
#include "content/PublicationLayout.hpp"
#include "content/ReleaseInspector.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "support/LimitedStoreFiles.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"

namespace haylen::test {

ContentAppFixture::ContentAppFixture(std::shared_ptr<const content::ModuleCompiler> compiler) : release(std::move(compiler)) {
    game = makeGame();
    releaseGame();
}

void ContentAppFixture::releaseGame() {
    release.build(io::MemoryPackage("source", game));
    publish(game);
}

ContentAppFixture::Files ContentAppFixture::makeGame(bool updatesItself) const {
    const std::string manifest = R"({"name": "Content", "identifier": "com.haylen.app.tests", "content": {"updates": {"baseUrl": ")" + server.getUrl() + R"(", "enabled": )" + (updatesItself ? "true" : "false") + R"(}, "delivery": [{"match": "levels/**", "mode": "onDemand"}, {"match": "music/**", "mode": "prefetch"}]}})";
    Files files;
    files.emplace("haylen.json", TestFiles::bytes(manifest));
    files.emplace("source/main.lua", TestFiles::bytes("started = true"));
    files.emplace("content/data/config.json", TestFiles::bytes(R"({"level": 1})"));
    files.emplace("content/levels/forest.json", TestFiles::bytes(R"({"trees": 12})"));
    files.emplace("content/music/theme.ogg", TestFiles::randomBytes(300 * 1024, 3));
    return files;
}

ContentAppFixture::Files ContentAppFixture::getForest() {
    Files files;
    files.emplace("content/levels/forest.tmj", TestFiles::bytes(R"({"type": "map", "orientation": "orthogonal", "renderorder": "right-down", "width": 1, "height": 1, "tilewidth": 16, "tileheight": 16, "tilesets": [{"firstgid": 1, "source": "trees.tsj"}], "layers": [{"id": 1, "type": "tilelayer", "name": "ground", "width": 1, "height": 1, "data": [1]}]})"));
    files.emplace("content/levels/trees.tsj", TestFiles::bytes(R"({"type": "tileset", "name": "trees", "tilewidth": 16, "tileheight": 16, "tilecount": 1, "columns": 1, "image": "trees.png", "imagewidth": 16, "imageheight": 16, "margin": 0, "spacing": 0, "transparentcolor": "#ff00ff"})"));
    files.emplace("content/levels/trees.png", TestFiles::pngImage(16, 16, 0xFFFF00FFU));
    return files;
}

void ContentAppFixture::publish(const Files& files) const {
    const tools::content::ChannelPublisher publisher(release.getKeys(), release.getContentKeyId(), release.getSharedSigningKey());
    static_cast<void>(publisher.publish(io::MemoryPackage("source", files), tree.getPath(), {.profile = std::string(ReleaseFixture::kProfile), .appBuild = ReleaseFixture::kAppBuild, .channel = "stable", .release = release.getFolder()}));
}

std::filesystem::path ContentAppFixture::shipWithoutContent() {
    const std::filesystem::path folder = shipped.getPath() / std::to_string(++ships);
    std::filesystem::create_directories(folder);

    for (const std::string_view manifest : {content::ReleasePackage::kAppManifestFile, content::ReleasePackage::kContentManifestFile}) {
        std::filesystem::copy_file(release.getFolder() / manifest, folder / manifest);
    }

    const tools::content::ReleaseInspector inspector(release.getKeys(), {release.getSigningKey().getVerifyingKey()});
    for (const content::ShardReference& shard : inspector.inspect(release.getFolder()).app.envelope.shards) {
        std::filesystem::copy_file(release.getFolder() / shard.getFileName(), folder / shard.getFileName());
    }

    return folder;
}

tools::content::ReleaseStager::Start ContentAppFixture::shipToPage(const std::filesystem::path& folder) {
    const tools::content::ReleaseInspector inspector(release.getKeys(), {release.getSigningKey().getVerifyingKey()});
    tools::content::ReleaseStager::Layout layout = tools::content::ReleaseStager(inspector, {}).stage(release.getFolder(), folder, std::nullopt, std::nullopt, tools::content::ReleaseStager::Content::None);
    std::filesystem::copy(release.getFolder(), tree.getPath() / "page");
    remoteAddress = server.getUrl() + "page/";
    return std::move(layout.start);
}

void ContentAppFixture::setPacksStatus(int status) {
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(tree.getPath() / content::PublicationLayout::kPacksFolder)) {
        if (entry.is_regular_file()) {
            server.setStatus(entry.path().lexically_relative(tree.getPath()).generic_string(), status);
        }
    }
}

std::filesystem::path ContentAppFixture::ship() {
    const std::filesystem::path folder = shipped.getPath() / std::to_string(++ships);
    const tools::content::ReleaseInspector inspector(release.getKeys(), {release.getSigningKey().getVerifyingKey()});
    static_cast<void>(tools::content::ReleaseStager(inspector, {}).stage(release.getFolder(), folder, std::nullopt, std::nullopt));
    return folder;
}

void ContentAppFixture::shipExpansion() {
    game.erase("content/levels/forest.json");
    const std::string manifest = R"({"name": "Packs", "identifier": "com.haylen.app.tests", "content": {"delivery": [{"match": "expansion/**", "pack": "expansion"}]}})";
    game["haylen.json"] = TestFiles::bytes(manifest);
    game.emplace("content/expansion/island.json", TestFiles::bytes(R"({"palms": 7})"));
    release.build(io::MemoryPackage("source", game));

    const tools::content::ReleaseInspector inspector(release.getKeys(), {release.getSigningKey().getVerifyingKey()});
    const core::AppConfig config = core::AppConfig::fromJson(core::Json::parse(manifest));
    static_cast<void>(tools::content::ReleaseStager(inspector, config.content).stage(release.getFolder(), shipped.getPath() / "app", std::nullopt, shipped.getPath() / "packs", tools::content::ReleaseStager::Content::All));
}

void ContentAppFixture::run(const std::filesystem::path& folder) {
    run(io::Package::openFolder(folder));
}

void ContentAppFixture::stop() {
    engine = nullptr;
    app.reset();
}

void ContentAppFixture::run(std::shared_ptr<const io::Package> files) {
    stop();
    const content::VerifyingKey trusted = release.getSigningKey().getVerifyingKey();
    std::unique_ptr<content::StoreFiles> storeFiles;
    if (storeRoom || !storePersistent) {
        storeFiles = std::make_unique<LimitedStoreFiles>(storeFolder.getPath(), storeRoom.value_or(std::uint64_t{1} << 30), storePersistent);
    } else {
        storeFiles = std::make_unique<content::FolderStoreFiles>(storeFolder.getPath());
    }

    auto store = storeRefused ? nullptr : std::make_shared<content::LocalStore>(std::move(storeFiles), release.getCompatibility().application, ReleaseFixture::kAppBuild);
    package = std::make_shared<content::ReleasePackage>(std::move(files), release.getKeys(), std::span(&trusted, 1), release.getCompatibility(), std::move(store), nullptr, remoteAddress);
    app = play({.gpuDevice = [this] { return std::make_unique<gpu::NullDevice>(language); }, .wrapPackage = [this](const std::shared_ptr<io::Package>&) { return package; }});
    engine = &app->engine();
}

bool ContentAppFixture::frameUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }

        engine->frame(1.0 / 60.0);
    }

    return true;
}

bool ContentAppFixture::hasStarted() const {
    return started;
}

std::unique_ptr<EngineFixture> ContentAppFixture::play(EngineFixture::Options options) {
    started = false;
    // clang-format off
    auto application = std::make_unique<TestApplication>([this](core::Engine& running) {
        started = true;
        if (onStart) {
            onStart(running);
        }
    }, configurePlugins);
    // clang-format on
    return std::make_unique<EngineFixture>(std::map<std::string, std::string>{}, std::move(application), std::move(options));
}

} // namespace haylen::test
