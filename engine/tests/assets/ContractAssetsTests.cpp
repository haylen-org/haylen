#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "NotesPlugin.h"
#include "core/SinkCollector.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/assets/ContractAsset.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/TypeProvider.hpp"
#include "haylen/assets/TypesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "support/ContractFailure.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::assets {

// Plugins of every language add asset types through `haylen.assets.Types` and hold assets through `haylen.assets.Assets`, such as the notes of a plugin of C, whose assets load, reload in place and leave the cache like the assets of the engine.
class ContractAssetsTest : public ::testing::Test {
  protected:
    // An asset type of C++ with the name that a test gives, which only the checks of the registry read.
    class NamedType final : public TypeProvider {
      public:
        explicit NamedType(std::string_view typeName) noexcept : name(typeName) {}

        [[nodiscard]] TypeClient::Description describe() noexcept override {
            return {.name = name, .reloads = false};
        }
        void listExtensions(HaylenSink) noexcept override {}
        void listOptions(HaylenSink) noexcept override {}
        [[nodiscard]] AssetClient decode(io::PackageReaderClient file, const AssetClient::Request&) override {
            file.release();
            throw core::ContractError(HAYLEN_RESULT_FAILED, "The type of the test decodes nothing.");
        }

      private:
        std::string_view name;
    };

    // How a load in the background ended, kept past the callback whose text it copies.
    struct Outcome {
        HaylenHandle asset = 0;
        std::string code;
        std::string message;

        [[nodiscard]] static Outcome from(const AssetsClient::Loaded& loaded) {
            return {.asset = loaded.asset, .code = std::string(loaded.code), .message = std::string(loaded.message)};
        }
    };

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    [[nodiscard]] static std::int64_t getLines(HaylenInstance value) {
        return static_cast<const TestNote*>(value.pointer)->lines;
    }

    [[nodiscard]] const TestNotesTable& getNotes() {
        notesObject = fixture.engine().findObject(core::Names::intern(TEST_NOTES_SERVICE));
        return *static_cast<const TestNotesTable*>(notesObject.table);
    }

    [[nodiscard]] std::uint32_t getReleases() {
        return getNotes().getReleases(notesObject.self);
    }

    test::EngineFixture fixture{{{"content/notes/two.note", "a\nb\n"}, {"content/notes/three.memo", "a\nb\nc\n"}, {"content/data.json", "{}"}}, nullptr, {.appPlugins = {{.id = "c-notes", .entry = &haylen_plugin_c_notes}}}};
    HaylenObject notesObject{};
};

TEST_F(ContractAssetsTest, ATypeOfAPluginLoadsReloadsInPlaceAndEndsWithItsOwner) {
    fixture.frames(1);
    Manager& assets = fixture.engine().getAssets();
    const std::uint32_t releases = getReleases();
    EXPECT_EQ(assets.getTypeForPath("notes/two.note"), "c-notes.note");

    std::shared_ptr<ContractAsset> note = assets.load<std::shared_ptr<ContractAsset>>("c-notes.note", "notes/two.note");
    EXPECT_EQ(getLines(note->getValue()), 2);
    EXPECT_EQ(getNotes().getFinalizes(notesObject.self), 1U);

    // A changed file updates the asset in place, so every holder sees the new content.
    fixture.package().setFile("content/notes/two.note", bytes("a\nb\nc\n"));
    EXPECT_EQ(assets.reload("notes/two.note"), (Manager::Reload{.inPlace = 1, .stale = 0}));
    EXPECT_EQ(getLines(note->getValue()), 3);
    EXPECT_EQ(getNotes().getReloads(notesObject.self), 1U);

    // The end of the owner removes the type, while the asset stays with its holder until it lets go.
    getNotes().retire(notesObject.self);
    EXPECT_FALSE(assets.hasType("c-notes.note"));
    EXPECT_EQ(getLines(note->getValue()), 3);
    EXPECT_EQ(getReleases(), releases);

    note.reset();
    EXPECT_EQ(getReleases(), releases + 1);
}

TEST_F(ContractAssetsTest, APluginHoldsAnAssetUntilItsOwnerEnds) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto service = engine.getClient<AssetsClient>();
    const auto lifetimes = engine.getClient<core::LifetimesClient>();
    const std::uint32_t releases = getReleases();
    const HaylenOwner owner = lifetimes.create({});

    // A load without a type takes the type of the extension, and shares the asset that a load of C++ holds.
    const HaylenHandle held = service.load("", "notes/two.note", core::Variant(), owner);
    const HaylenInstance value = service.getValue(held);
    EXPECT_EQ(getLines(value), 2);
    EXPECT_EQ(engine.getAssets().load<std::shared_ptr<ContractAsset>>("c-notes.note", "notes/two.note")->getValue().pointer, value.pointer);
    EXPECT_EQ(getReleases(), releases);

    lifetimes.end(owner);
    EXPECT_EQ(getReleases(), releases + 1);
    EXPECT_THROW(static_cast<void>(service.getValue(held)), core::ContractError);
}

TEST_F(ContractAssetsTest, AnAssetOfTheEngineHasNoValueForPlugins) {
    fixture.frames(1);
    const auto service = fixture.engine().getClient<AssetsClient>();
    const HaylenHandle data = service.load("json", "data.json", core::Variant(), 0);

    try {
        static_cast<void>(service.getValue(data));
        FAIL() << "An asset of the engine handed a plugin a value.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_UNSUPPORTED);
    }

    service.release(data);
    EXPECT_THROW(service.release(data), core::ContractError);
}

TEST_F(ContractAssetsTest, APreloadCallsBackWithTheAssetOrTheFailure) {
    fixture.frames(1);
    const auto service = fixture.engine().getClient<AssetsClient>();
    std::optional<Outcome> note;
    std::optional<Outcome> missing;
    service.preload("", "notes/two.note", core::Variant(), 0, core::ContractCallback::make<AssetsClient::Loaded>([&note](const AssetsClient::Loaded& loaded) { note = Outcome::from(loaded); }));
    service.preload("c-notes.note", "notes/missing.note", core::Variant(), 0, core::ContractCallback::make<AssetsClient::Loaded>([&missing](const AssetsClient::Loaded& loaded) { missing = Outcome::from(loaded); }));

    ASSERT_TRUE(fixture.frameUntil([&note, &missing] { return note.has_value() && missing.has_value(); }));
    EXPECT_EQ(note->code + note->message, "");
    EXPECT_EQ(getLines(service.getValue(note->asset)), 2);
    EXPECT_EQ(missing->asset, 0U);
    EXPECT_EQ(missing->code, "missing");
    EXPECT_NE(missing->message.find("notes/missing.note"), std::string::npos);
}

// A plugin loads the assets of a level together as a script does, hears how far they are, finds the group of the app by its name and lets it go.
TEST_F(ContractAssetsTest, APluginLoadsAndUnloadsAGroup) {
    fixture.frames(1);
    const auto service = fixture.engine().getClient<AssetsClient>();
    const std::array entries{AssetsClient::GroupEntry::toC({.path = "notes/", .type = "c-notes.note"}), AssetsClient::GroupEntry::toC({.path = "data.json"}), AssetsClient::GroupEntry::toC({.path = "missing.json"})};
    service.defineGroup("level", entries);

    std::vector<float> shares;
    std::optional<std::vector<std::string>> failures;
    // clang-format off
    service.preloadGroup("level", 0, core::ContractCallback::make<AssetsClient::GroupEvent>([&shares, &failures](const AssetsClient::GroupEvent& event) {
        shares.push_back(event.progress);
        if (event.kind == AssetsClient::GroupEventKind::Loaded) {
            failures.emplace();
            for (const HaylenString& failure : event.failures) {
                failures->emplace_back(core::ContractValues::fromC(failure));
            }
        }
    }));
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&failures] { return failures.has_value(); }));
    ASSERT_EQ(failures->size(), 1U);
    EXPECT_TRUE(failures->front().starts_with("missing.json: ")) << failures->front();
    EXPECT_TRUE(std::ranges::is_sorted(shares));
    EXPECT_EQ(shares.back(), 1.0F);
    EXPECT_TRUE(service.getGroup("level").loaded);
    EXPECT_TRUE(fixture.engine().getAssets().isGroupLoaded("level"));

    std::vector<std::string> paths;
    core::SinkCollector<AssetsClient::GroupPath> collector([&paths](const AssetsClient::GroupPath& item) { paths.emplace_back(item.path); });
    service.listGroupPaths("level", collector.getSink());
    collector.check();
    EXPECT_EQ(paths, (std::vector<std::string>{"notes/two.note", "data.json", "missing.json"}));

    service.unloadGroup("level");
    EXPECT_FALSE(service.getGroup("level").loaded);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { service.unloadGroup("village"); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { service.preloadGroup("village", 0, core::ContractCallback::make<AssetsClient::GroupEvent>([](const AssetsClient::GroupEvent&) {})); }), "notFound");
}

TEST_F(ContractAssetsTest, RefusesATypeWithoutTheIdOfItsPluginOrWithATakenName) {
    fixture.frames(1);
    const auto types = fixture.engine().getClient<TypesClient>();
    for (const std::string_view name : {"note", "haylen.note", "c-notes.Note", "c-notes.note"}) {
        NamedType type(name);
        try {
            types.add(type.getClient(), test::Owners::make(fixture.engine()));
            ADD_FAILURE() << "The registry added the asset type " << name << ".";
        } catch (const core::ContractError& failure) {
            EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_INVALID) << name;
        }
    }
}

TEST_F(ContractAssetsTest, AReplacementLoadsInThePlaceOfATypeOfAPluginUntilItIsRemoved) {
    fixture.frames(1);
    Manager& assets = fixture.engine().getAssets();
    const auto types = fixture.engine().getClient<TypesClient>();
    NamedType replacement("c-notes.note");
    const HaylenHandle replaced = types.replace(replacement.getClient(), test::Owners::make(fixture.engine()));

    try {
        static_cast<void>(assets.load<std::shared_ptr<ContractAsset>>("c-notes.note", "notes/two.note"));
        FAIL() << "The type that the replacement took the place of loaded the note.";
    } catch (const LoadError& failure) {
        EXPECT_NE(std::string_view(failure.what()).find("decodes nothing"), std::string_view::npos);
    }

    types.remove(replaced);
    EXPECT_EQ(getLines(assets.load<std::shared_ptr<ContractAsset>>("c-notes.note", "notes/two.note")->getValue()), 2);
}

TEST_F(ContractAssetsTest, RefusesAReplacementOfATypeOfTheEngineOrOfNoType) {
    fixture.frames(1);
    const auto types = fixture.engine().getClient<TypesClient>();
    for (const std::string_view name : {"json", "c-notes.memo"}) {
        NamedType replacement(name);
        try {
            types.replace(replacement.getClient(), test::Owners::make(fixture.engine()));
            ADD_FAILURE() << "The registry replaced the asset type " << name << ".";
        } catch (const core::ContractError& failure) {
            EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_INVALID) << name;
        }
    }
}

TEST_F(ContractAssetsTest, ExtensionsOfAPluginLoadAsATypeUntilTheirOwnerEnds) {
    fixture.frames(1);
    Manager& assets = fixture.engine().getAssets();
    const auto types = fixture.engine().getClient<TypesClient>();
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const std::vector<HaylenString> extensions{core::ContractValues::toC(".memo")};
    EXPECT_EQ(assets.findTypeForPath("notes/three.memo"), "");

    types.addExtensions("c-notes.note", extensions, owner);
    EXPECT_EQ(assets.getTypeForPath("notes/three.memo"), "c-notes.note");
    EXPECT_EQ(getLines(assets.load<std::shared_ptr<ContractAsset>>("c-notes.note", "notes/three.memo")->getValue()), 3);

    lifetimes.end(owner);
    EXPECT_EQ(assets.findTypeForPath("notes/three.memo"), "");
    EXPECT_THROW(types.addExtensions("c-notes.missing", extensions, test::Owners::make(fixture.engine())), core::ContractError);
}

} // namespace haylen::assets
