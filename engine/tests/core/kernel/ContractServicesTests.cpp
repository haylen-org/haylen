#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "CounterPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppClient.hpp"
#include "haylen/core/AppConfigClient.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/FramesClient.hpp"
#include "haylen/core/JobsClient.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/ProfilerClient.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/SnapshotsClient.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/StartHoldsClient.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/ReturnOverlayStyle.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/Owners.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestApplication.hpp"
#include "support/TestPaths.hpp"

namespace haylen::core {

// The services of the contract that each engine provides: the types of plugins, which the inspector, tweens and other plugins reach, the events of plugins, which C++ and C hear, owners that release callbacks once, jobs that end on the frame thread, chained structs, the sinks of the log and the profiler, and the holds of the start.
class ContractServicesTest : public ::testing::Test {
  protected:
    // A fixture whose app runs the hook when it starts and adds its plugins at every start.
    class Fixture final : public test::EngineFixture {
      public:
        Fixture(std::function<void(Engine&)> start, std::function<void(PluginSet&)> configure) : EngineFixture({}, nullptr, {}, [start = std::move(start), configure = std::move(configure)] { return std::make_unique<test::TestApplication>(start, configure); }) {}
    };

    static void collectArgument(void* user, const void* item) {
        const AppClient::Argument argument = AppClient::Argument::fromC(*static_cast<const HaylenCoreAppArgument*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(argument.text);
    }

    // An event of the tests that C++ publishes and plugins hear through the contract.
    struct Pinged {
        std::int64_t count = 0;

        static void describe(TypeBuilder<Pinged>& type) {
            type.name("TestPinged").category(TypeDescriptor::Category::Event).field<&Pinged::count>("count");
        }
    };

    // Counts how many times the callback that holds it was released, which happens when its last copy goes.
    class Witness final {
      public:
        explicit Witness(int& counter) noexcept : releases(counter) {}
        Witness(const Witness&) = delete;
        Witness& operator=(const Witness&) = delete;
        ~Witness() {
            ++releases;
        }

      private:
        int& releases;
    };

    // A plugin that holds the start of the app from its start, under an owner that the test ends.
    class Holder final : public Plugin {
      public:
        explicit Holder(double bound) noexcept : seconds(bound) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.holder");
            definition.setName("Holder");
            definition.require(LifetimesClient::kName, lifetimesObject);
            definition.require(StartHoldsClient::kName, holdsObject);
        }

        void start(Engine&) override {
            const LifetimesClient lifetimes(lifetimesObject);
            owner = lifetimes.create({.parent = 0, .next = nullptr});
            StartHoldsClient(holdsObject).hold({.owner = owner, .seconds = seconds, .reason = "the save of the player", .next = nullptr});
        }

        void release() const {
            LifetimesClient(lifetimesObject).end(owner);
        }

      private:
        double seconds;
        HaylenObject lifetimesObject{};
        HaylenObject holdsObject{};
        HaylenOwner owner = 0;
    };

    // A plugin that reads where the frames are from its hook of `haylen.stage.update`.
    class Watcher final : public Plugin {
      public:
        void define(PluginDefinition& definition) override {
            definition.setId("test.watcher");
            definition.setName("Watcher");
            definition.require(FramesClient::kName, framesObject);
            definition.hook<&Watcher::update>(Stages::kUpdate);
        }

        void update(Engine&, const StageContext&) {
            seen = FramesClient(framesObject).getMarker();
        }

        FramesClient::Marker seen{};

      private:
        HaylenObject framesObject{};
    };

    // A part of the snapshots whose state is one number, kept by step.
    class Gauge final : public SnapshotPartProvider {
      public:
        std::uint64_t save(std::uint64_t step) override {
            saved[step % saved.size()] = value;
            return static_cast<std::uint64_t>(value);
        }

        void restore(std::uint64_t step) override {
            value = saved[step % saved.size()];
        }

        void discard(std::uint64_t) noexcept override {}

        std::int64_t value = 0;

      private:
        std::array<std::int64_t, 8> saved{};
    };

    // The accessors of the type `test.Pair` of a plugin, whose property `gauge` and method `swap` take and give the gauge of another plugin.
    class PairAccessors final : public TypeAccessorsProvider {
      public:
        explicit PairAccessors(std::uint32_t gauges) noexcept : gaugeType(gauges) {}

        const Variant& read(HaylenInstance, std::uint32_t) override {
            return give(gauge);
        }

        void write(HaylenInstance, std::uint32_t, const Variant& value) override {
            gauge = take(value);
        }

        const Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant> arguments) override {
            return give(std::exchange(gauge, take(ContractValues::fromCallVariant(arguments[0]))));
        }

        bool isValid(HaylenInstance) noexcept override {
            return true;
        }

        const void* gauge = nullptr;

      private:
        [[nodiscard]] static const void* take(const Variant& value) {
            return value.isNil() ? nullptr : value.getObject().pointer;
        }

        [[nodiscard]] const Variant& give(const void* object) {
            result = Variant::fromObject({.pointer = object, .typeId = gaugeType});
            return result;
        }

        std::uint32_t gaugeType;
        Variant result;
    };

    struct Keeper {
        std::int64_t place = 0;

        static void describe(TypeBuilder<Keeper>& type) {
            type.name("TestKeeper").field<&Keeper::place>("place");
        }
    };

    // A type of C++ whose properties hold what only a description tells: an enum, texts to pick from, a list of one kind, a value that may be missing and an object of a type.
    struct Lantern final : Keeper {
        TypeDescriptor::Category category = TypeDescriptor::Category::Event;
        std::string color = "amber";
        std::vector<math::Vec2> path;
        std::optional<float> limit;
        const Keeper* keeper = nullptr;

        static void describe(TypeBuilder<Lantern>& type) {
            // clang-format off
            type.name("TestLantern")
                .base<Keeper>()
                .field<&Lantern::category>("category")
                .field<&Lantern::color>("color", {.defaultValue = Variant::fromString("amber"), .choices = {"amber", "white"}})
                .field<&Lantern::path>("path")
                .field<&Lantern::limit>("limit")
                .field<&Lantern::keeper>("keeper");
            // clang-format on
        }
    };

    [[nodiscard]] static TypesClient::PropertyDescription propertyAt(const TypesClient::Description& description, std::size_t index) {
        return TypesClient::PropertyDescription::fromC(description.properties[index]);
    }

    static void collectHash(void* user, const void* item) {
        const SnapshotsClient::PartHash hash = SnapshotsClient::PartHash::fromC(*static_cast<const HaylenCoreSnapshotsPartHash*>(item));
        auto& texts = *static_cast<std::string*>(user);
        texts += std::string(hash.name) + "=" + std::to_string(hash.hash);
    }

    template <typename Client> [[nodiscard]] static Client find(const Engine& engine) {
        return Client(engine.findObject(Names::intern(Client::kName)));
    }

    [[nodiscard]] static const TestCounterTable& getCounter(const Engine& engine, void*& self) {
        const HaylenObject counter = engine.findObject(Names::intern(TEST_COUNTER_SERVICE));
        self = counter.self;
        return *static_cast<const TestCounterTable*>(counter.table);
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    [[nodiscard]] static std::string messageOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.what();
        }

        return {};
    }

    static void addCounter(PluginSet& set) {
        set.add("c-counter", &haylen_plugin_c_counter);
    }
};

TEST_F(ContractServicesTest, RegistersTheTypesOfPluginsForTheInspectorTweensAndOtherPlugins) {
    Fixture fixture(nullptr, &ContractServicesTest::addCounter);
    Engine& engine = fixture.engine();
    void* self = nullptr;
    const TestCounterTable& counter = getCounter(engine, self);
    TestCounterGauge* gauge = counter.getGauge(self);

    const TypeDescriptor* type = engine.getTypes().find("c-counter.Gauge");
    ASSERT_NE(type, nullptr);
    const TypeDescriptor::Property* level = type->findProperty("level");
    ASSERT_NE(level, nullptr);
    EXPECT_TRUE(level->getFlags().animate);
    EXPECT_TRUE(level->getFlags().inspect);
    EXPECT_EQ(level->getRange(), (TypeDescriptor::Range{.min = 0.0, .max = 10.0, .step = 0.0}));
    EXPECT_EQ(level->getDefaultValue(), Variant::fromNumber(1.0));
    EXPECT_EQ(level->getGroup(), "Gauge");
    EXPECT_EQ(level->getHint(), "How full the gauge is.");

    // A default of null names no default.
    const TypeDescriptor* ticked = engine.getTypes().find("c-counter.Ticked");
    ASSERT_NE(ticked, nullptr);
    ASSERT_NE(ticked->findProperty("count"), nullptr);
    EXPECT_FALSE(ticked->findProperty("count")->getDefaultValue().has_value());
    EXPECT_TRUE(ticked->findProperty("count")->getGroup().empty());

    // Another plugin finds the members once and reads, writes and calls them by their ids.
    const TypesClient types = find<TypesClient>(engine);
    const std::uint32_t id = types.find("c-counter.Gauge");
    const std::uint32_t property = types.findProperty(id, "level");
    const HaylenInstance instance{.type = id, .pointer = gauge};
    EXPECT_DOUBLE_EQ(types.read(instance, property).getNumber(), 1.0);
    types.write(instance, property, Variant::fromNumber(3.0));
    EXPECT_DOUBLE_EQ(gauge->level, 3.0);
    EXPECT_EQ(resultOf([&] { types.write(instance, property, Variant::fromString("Full")); }), HAYLEN_RESULT_INVALID);
    static_cast<void>(types.invoke(instance, types.findMethod(id, "reset"), {}));
    EXPECT_DOUBLE_EQ(gauge->level, 0.0);
    EXPECT_EQ(resultOf([&] { static_cast<void>(types.findProperty(id, "volume")); }), HAYLEN_RESULT_NOT_FOUND);

    // A tween animates the property and the inspector lists it, as they do for a type of the engine.
    const LifetimeSource lifetime;
    auto tween = std::make_shared<PropertyTween>(0.5F);
    tween->addTrack(PropertyTrack::forProperty(*type, gauge, "level", lifetime.getLifetime(), TweenProperty::to(Variant::fromNumber(5.0))));
    engine.getService<TweenManager>().add(tween);
    fixture.frames(40);
    EXPECT_DOUBLE_EQ(gauge->level, 5.0);

    debug::TypeInspector& inspector = engine.getService<debug::DebugPlugin>().getInspector();
    inspector.watch("gauge", *type, gauge, lifetime.getLifetime());
    debug::Inspector::Listing listing;
    inspector.list(debug::Inspector::splitPath("objects.gauge"), listing);
    ASSERT_EQ(listing.entries.size(), 1U);
    EXPECT_EQ(listing.entries[0].key, "level");
    EXPECT_EQ(listing.entries[0].value, "5");

    // An object that its plugin retired is stale, and nothing of it is read.
    gauge->retired = true;
    EXPECT_EQ(resultOf([&] { static_cast<void>(types.read(instance, property)); }), HAYLEN_RESULT_STALE);
    gauge->retired = false;
}

// A binding of a language and a tool learn from the description alone what the properties of a type hold and how to convert them.
TEST_F(ContractServicesTest, DescribesTheRegisteredTypesToPlugins) {
    Fixture fixture(nullptr, &ContractServicesTest::addCounter);
    Engine& engine = fixture.engine();
    engine.getTypes().add<Keeper>();
    engine.getTypes().add<Lantern>();
    const TypesClient types = find<TypesClient>(engine);

    // The type of a plugin comes back as it was registered.
    const TypesClient::Description gauge = types.describe(types.find("c-counter.Gauge"));
    EXPECT_EQ(gauge.name, "c-counter.Gauge");
    EXPECT_EQ(gauge.category, TypesClient::Category::Object);
    EXPECT_TRUE(gauge.eventName.empty());
    ASSERT_EQ(gauge.properties.size(), 1U);
    const TypesClient::Property level = propertyAt(gauge, 0).property;
    EXPECT_EQ(level.name, "level");
    EXPECT_EQ(level.kind, TypesClient::Kind::Number);
    EXPECT_EQ(level.access, TypesClient::Access::ReadWrite);
    EXPECT_TRUE(std::ranges::equal(level.marks, std::array{static_cast<std::uint32_t>(TypesClient::Mark::Animate), static_cast<std::uint32_t>(TypesClient::Mark::Inspect)}));
    EXPECT_DOUBLE_EQ(level.range.max, 10.0);
    EXPECT_EQ(level.defaultValue, Variant::fromNumber(1.0));
    EXPECT_EQ(level.group, "Gauge");
    ASSERT_EQ(gauge.methods.size(), 1U);
    EXPECT_EQ(TypesClient::Method::fromC(gauge.methods[0]).name, "reset");

    // An event of the engine tells the name that listeners use and the type of the object it carries.
    const TypesClient::Description entered = types.describe(engine.getTypes().get<SceneManager::SceneEntered>().getId());
    EXPECT_EQ(entered.category, TypesClient::Category::Event);
    EXPECT_EQ(entered.eventName, "sceneEntered");
    ASSERT_FALSE(entered.properties.empty());
    EXPECT_EQ(propertyAt(entered, 0).property.kind, TypesClient::Kind::Object);
    EXPECT_EQ(propertyAt(entered, 0).objectType, "Scene");

    // A type names its base and lists only what it declares itself.
    const TypesClient::Description lantern = types.describe(types.find("TestLantern"));
    EXPECT_EQ(lantern.base, "TestKeeper");
    ASSERT_EQ(lantern.properties.size(), 5U);
    const TypesClient::PropertyDescription category = propertyAt(lantern, 0);
    EXPECT_EQ(category.property.kind, TypesClient::Kind::Integer);
    ASSERT_EQ(category.enumValues.size(), 2U);
    EXPECT_EQ(TypesClient::EnumValue::fromC(category.enumValues[1]).name, "event");
    EXPECT_EQ(TypesClient::EnumValue::fromC(category.enumValues[1]).value, 1);

    const TypesClient::PropertyDescription color = propertyAt(lantern, 1);
    EXPECT_EQ(color.property.defaultValue, Variant::fromString("amber"));
    ASSERT_EQ(color.choices.size(), 2U);
    EXPECT_EQ(ContractValues::fromC(color.choices[1]), "white");
    EXPECT_TRUE(color.enumValues.empty());
    EXPECT_FALSE(color.hasItemKind);

    const TypesClient::PropertyDescription path = propertyAt(lantern, 2);
    EXPECT_EQ(path.property.kind, TypesClient::Kind::List);
    EXPECT_TRUE(path.hasItemKind);
    EXPECT_EQ(path.itemKind, TypesClient::Kind::Vec2);
    EXPECT_FALSE(path.nullable);
    EXPECT_TRUE(propertyAt(lantern, 3).nullable);
    EXPECT_EQ(propertyAt(lantern, 4).objectType, "TestKeeper");

    EXPECT_EQ(resultOf([&] { static_cast<void>(types.describe(static_cast<std::uint32_t>(engine.getTypes().size()))); }), HAYLEN_RESULT_NOT_FOUND);
}

// An object crosses for the length of a read, a write or a call, and nothing that keeps a value takes one.
TEST_F(ContractServicesTest, HandsObjectsToTheReadsWritesAndMethodsOfPlugins) {
    Fixture fixture(nullptr, &ContractServicesTest::addCounter);
    Engine& engine = fixture.engine();
    void* self = nullptr;
    TestCounterGauge* gauge = getCounter(engine, self).getGauge(self);

    const TypesClient types = find<TypesClient>(engine);
    PairAccessors accessors(types.find("c-counter.Gauge"));
    const std::array properties{TypesClient::Property::toC({.name = "gauge", .kind = TypesClient::Kind::Object, .access = TypesClient::Access::ReadWrite})};
    const std::array methods{TypesClient::Method::toC({.name = "swap", .arity = 1})};
    const std::uint32_t pair = types.add({.name = "test.Pair", .category = TypesClient::Category::Object, .properties = properties, .methods = methods}, TypeAccessorsClient(accessors.getObject()));
    const HaylenInstance target{.type = pair, .pointer = &accessors};
    const std::uint32_t property = types.findProperty(pair, "gauge");
    const std::uint32_t swap = types.findMethod(pair, "swap");

    const Variant given = Variant::fromObject({.pointer = gauge, .typeId = types.find("c-counter.Gauge")});
    types.write(target, property, given);
    EXPECT_EQ(accessors.gauge, gauge);
    EXPECT_EQ(types.read(target, property), given);
    EXPECT_EQ(types.invoke(target, swap, std::array{ContractValues::toCallVariant(Variant())}), given);
    EXPECT_TRUE(types.read(target, property).isNil());

    // The event names the scene by its C++ type, and the contract by the id of that type.
    Scene scene;
    const SceneManager::SceneEntered entered{.scene = &scene};
    const std::uint32_t event = engine.getTypes().get<SceneManager::SceneEntered>().getId();
    const Variant shown = types.read({.type = event, .pointer = const_cast<SceneManager::SceneEntered*>(&entered)}, types.findProperty(event, "scene"));
    EXPECT_EQ(shown, Variant::of(&scene));
    EXPECT_EQ(shown.getObject().typeId, engine.getTypes().get<Scene>().getId());

    // A list keeps its items, so an object inside it is refused.
    const std::array items{ContractValues::toCallVariant(given)};
    HaylenVariant list{};
    list.kind = HAYLEN_VARIANT_LIST;
    list.value.list = {.items = items.data(), .count = items.size()};
    EXPECT_EQ(messageOf([&] { static_cast<void>(types.invoke(target, swap, std::array{list})); }), "An object lasts only for the call that hands it out, so nothing can keep it, and a list or a map cannot hold it. Pass the object itself to \"read\", \"write\" or \"invoke\" of the type registry, or keep its handle.");

    gauge->retired = true;
    EXPECT_EQ(resultOf([&] { types.write(target, property, given); }), HAYLEN_RESULT_STALE);
    gauge->retired = false;
}

TEST_F(ContractServicesTest, DeliversTheEventsOfPluginsToCppAndToThePluginOfC) {
    Fixture fixture(nullptr, &ContractServicesTest::addCounter);
    Engine& engine = fixture.engine();
    void* self = nullptr;
    const TestCounterTable& counter = getCounter(engine, self);

    const TypeDescriptor* ticked = engine.getTypes().findEvent("c-counter.ticked");
    ASSERT_NE(ticked, nullptr);
    EXPECT_EQ(ticked->getName(), "c-counter.Ticked");

    const TypesClient types = find<TypesClient>(engine);
    const std::uint32_t count = types.findProperty(ticked->getId(), "count");
    std::vector<std::int64_t> counts;
    HaylenResult written = HAYLEN_RESULT_OK;
    // clang-format off
    const ScopedConnection heard(engine.getEvents().on(*ticked, [&](EventBus::Event& event) {
        const HaylenInstance value{.type = event.getType().getId(), .pointer = const_cast<void*>(event.getValue())};
        counts.push_back(types.read(value, count).getInteger());
        written = resultOf([&] { types.write(value, count, Variant::fromInteger(0)); });
    }));
    // clang-format on

    const std::uint32_t before = counter.getHeard(self);
    fixture.frames(3);
    const auto updates = static_cast<std::int64_t>(counter.getUpdates(self));
    EXPECT_EQ(counter.getHeard(self), before + 3);
    EXPECT_EQ(counter.getLastCount(self), updates);
    EXPECT_EQ(counts, (std::vector<std::int64_t>{updates - 2, updates - 1, updates}));
    EXPECT_EQ(written, HAYLEN_RESULT_INVALID);

    // A plugin publishes the events of its own types only.
    const EventsClient events = find<EventsClient>(engine);
    const Engine::AppStarted started;
    const HaylenInstance foreign{.type = engine.getTypes().get<Engine::AppStarted>().getId(), .pointer = const_cast<Engine::AppStarted*>(&started)};
    EXPECT_EQ(resultOf([&] { static_cast<void>(events.emit(foreign, "")); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { events.consume(); }), HAYLEN_RESULT_INVALID);
}

// A plugin that ships as a library keeps its C++ to itself, so the failure of its listener crosses the contract as a result with its sentence.
TEST_F(ContractServicesTest, ReportsAListenerOfALibraryThatThrows) {
    platform::NativeLibraries libraries;
    const platform::NativeLibraries::Library library = libraries.open(test::TestPaths::getNativeTestLibrary().string());
    auto* make = reinterpret_cast<void (*)(HaylenCallback*)>(libraries.findSymbol(library, "native_test_failing_listener"));
    ASSERT_NE(make, nullptr);
    HaylenCallback listener{};
    make(&listener);

    Fixture fixture(nullptr, {});
    Engine& engine = fixture.engine();
    find<EventsClient>(engine).listen(engine.getTypes().get<Engine::AppBackground>().getId(), listener, {.owner = test::Owners::make(engine), .priority = 0, .channel = "", .next = nullptr});
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    ASSERT_NE(engine.getError(), nullptr);
    EXPECT_STREQ(engine.getError()->what(), "The listener of the library failed.");
}

TEST_F(ContractServicesTest, ReleasesTheCallbacksOfAnOwnerOnceWhenItEnds) {
    Fixture fixture(nullptr, {});
    Engine& engine = fixture.engine();
    engine.getTypes().add<Pinged>();
    const std::uint32_t pinged = engine.getTypes().get<Pinged>().getId();
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    const EventsClient events = find<EventsClient>(engine);

    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenOwner child = lifetimes.create({.parent = owner, .next = nullptr});
    int releases = 0;
    int heard = 0;
    // clang-format off
    const auto listener = [&releases, &heard] {
        auto witness = std::make_shared<Witness>(releases);
        return ContractCallback::make<EventsClient::Delivery>([witness, &heard](const EventsClient::Delivery&) { ++heard; });
    };
    // clang-format on
    events.listen(pinged, listener(), {.owner = child, .priority = 0, .channel = "", .next = nullptr});

    engine.getEvents().emit(Pinged{.count = 1});
    EXPECT_EQ(heard, 1);

    lifetimes.end(owner);
    EXPECT_TRUE(lifetimes.isEnded(child));
    EXPECT_EQ(releases, 1);
    engine.getEvents().emit(Pinged{.count = 2});
    EXPECT_EQ(heard, 1);
    lifetimes.end(owner);
    EXPECT_EQ(releases, 1);

    // A registration under an owner that ended fails, and its callback is released too.
    EXPECT_EQ(resultOf([&] { events.listen(pinged, listener(), {.owner = child, .priority = 0, .channel = "", .next = nullptr}); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(releases, 2);
}

TEST_F(ContractServicesTest, CallsTheEndOfAnOwnerOnceAndReleasesItsCallback) {
    Fixture fixture(nullptr, {});
    Engine& engine = fixture.engine();
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenOwner child = lifetimes.create({.parent = owner, .next = nullptr});
    int releases = 0;
    std::vector<HaylenOwner> ended;
    // clang-format off
    const auto watcher = [&releases, &ended] {
        auto witness = std::make_shared<Witness>(releases);
        return ContractCallback::make<LifetimesClient::Ended>([witness, &ended](const LifetimesClient::Ended& end) { ended.push_back(end.target); });
    };
    // clang-format on
    const HaylenHandle action = lifetimes.addEndAction(child, watcher());

    lifetimes.end(owner);
    EXPECT_EQ(ended, std::vector<HaylenOwner>{child});
    EXPECT_EQ(releases, 1);
    lifetimes.removeEndAction(action);
    EXPECT_EQ(releases, 1);

    // The owner 0 never ends and an owner that ended ends no more, so both refuse the callback and release it.
    EXPECT_EQ(resultOf([&] { static_cast<void>(lifetimes.addEndAction(0, watcher())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(lifetimes.addEndAction(child, watcher())); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(releases, 3);
    EXPECT_EQ(ended.size(), 1U);

    // An action that leaves before its owner releases its callback at once and never runs.
    const HaylenOwner lasting = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle removed = lifetimes.addEndAction(lasting, watcher());
    lifetimes.removeEndAction(removed);
    EXPECT_EQ(releases, 4);
    lifetimes.removeEndAction(removed);
    lifetimes.end(lasting);
    EXPECT_EQ(releases, 4);
    EXPECT_EQ(ended.size(), 1U);

    // A callback that fails inside the end of its owner reaches the frame as an error of the engine.
    const HaylenOwner failing = lifetimes.create({.parent = 0, .next = nullptr});
    lifetimes.addEndAction(failing, ContractCallback::make<LifetimesClient::Ended>([](const LifetimesClient::Ended&) { throw std::runtime_error("The end of the owner failed."); }));
    lifetimes.end(failing);
    fixture.frames(1);
    ASSERT_NE(engine.getError(), nullptr);
    EXPECT_STREQ(engine.getError()->what(), "The end of the owner failed.");
}

TEST_F(ContractServicesTest, EndsEveryJobOnceOnTheFrameThread) {
    Fixture fixture(nullptr, {});
    Engine& engine = fixture.engine();
    const JobsClient jobs = find<JobsClient>(engine);

    // How a job ended, which its completion records.
    struct Ended {
        HaylenHandle job = 0;
        JobsClient::Outcome outcome = JobsClient::Outcome::Completed;
        std::string message;
        std::thread::id thread;
    };

    std::vector<Ended> ended;
    // clang-format off
    const auto completion = [&ended] {
        return ContractCallback::make<JobsClient::Completion>([&ended](const JobsClient::Completion& end) {
            ended.push_back({.job = end.job, .outcome = end.outcome, .message = std::string(end.message), .thread = std::this_thread::get_id()});
        });
    };
    // clang-format on

    std::promise<void> gate;
    const std::shared_future<void> opened = gate.get_future().share();
    const HaylenHandle blocking = jobs.schedule(ContractCallback::make<JobsClient::Run>([opened](const JobsClient::Run&) { opened.wait(); }), {.pool = JobsClient::Pool::Task, .queue = 0, .after = {}, .owner = 0, .completion = completion(), .next = nullptr});
    const std::array after{blocking};
    const HaylenHandle waiting = jobs.schedule(ContractCallback::make<JobsClient::Run>([](const JobsClient::Run&) {}), {.pool = JobsClient::Pool::Task, .queue = 0, .after = after, .owner = 0, .completion = completion(), .next = nullptr});
    jobs.cancel(waiting);
    const HaylenHandle failing = jobs.schedule(ContractCallback::make<JobsClient::Run>([&jobs](const JobsClient::Run&) { jobs.fail("The disk is full."); }), {.pool = JobsClient::Pool::Io, .queue = 0, .after = {}, .owner = 0, .completion = completion(), .next = nullptr});
    gate.set_value();

    ASSERT_TRUE(fixture.frameUntil([&ended] { return ended.size() == 3; }));
    fixture.frames(2);
    ASSERT_EQ(ended.size(), 3U);
    for (const Ended& end : ended) {
        EXPECT_EQ(end.thread, std::this_thread::get_id());
        if (end.job == blocking) {
            EXPECT_EQ(end.outcome, JobsClient::Outcome::Completed);
        } else if (end.job == waiting) {
            EXPECT_EQ(end.outcome, JobsClient::Outcome::Cancelled);
        } else {
            EXPECT_EQ(end.job, failing);
            EXPECT_EQ(end.outcome, JobsClient::Outcome::Failed);
            EXPECT_EQ(end.message, "The disk is full.");
        }
    }

    EXPECT_EQ(resultOf([&] { jobs.cancel(waiting); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { jobs.fail("No job runs here."); }), HAYLEN_RESULT_INVALID);

    // A job that ended lets the jobs after it start at once, and its handle stays stale once a new job takes its place, while a handle that no job had is refused.
    const HaylenHandle later = jobs.schedule(ContractCallback::make<JobsClient::Run>([](const JobsClient::Run&) {}), {.pool = JobsClient::Pool::Task, .queue = 0, .after = after, .owner = 0, .completion = completion(), .next = nullptr});
    EXPECT_NE(later, blocking);
    EXPECT_EQ(resultOf([&] { jobs.cancel(blocking); }), HAYLEN_RESULT_STALE);
    const std::array unknown{later + 1000};
    EXPECT_EQ(resultOf([&] { static_cast<void>(jobs.schedule(ContractCallback::make<JobsClient::Run>([](const JobsClient::Run&) {}), {.pool = JobsClient::Pool::Task, .queue = 0, .after = unknown, .owner = 0, .completion = {}, .next = nullptr})); }), HAYLEN_RESULT_STALE);
    ASSERT_TRUE(fixture.frameUntil([&ended] { return ended.size() == 4; }));
    EXPECT_EQ(ended.back().job, later);
}

// The engine part of a plugin reads the settings of its entry of `haylen.json`, and an empty text for a plugin that the app gives none.
TEST_F(ContractServicesTest, HandsPluginsTheirSettingsAndTheSectionsOfHaylenJson) {
    // clang-format off
    test::EngineFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"maps": {"settings": {"style": "dark"}}}, "physics2d": {"subSteps": 8}})"},
        {"plugins/maps/plugin.json", R"({"contract": 1, "id": "maps", "name": "Maps", "version": "1.0.0", "description": "Draws maps.", "platforms": ["macos"], "settings": {"type": "object"}})"},
    });
    // clang-format on
    const AppConfigClient config = find<AppConfigClient>(fixture.engine());
    EXPECT_EQ(Json::parse(config.getSettings("maps")), Json::parse(R"({"style": "dark"})"));
    EXPECT_TRUE(config.getSettings("weather").empty());
    EXPECT_EQ(Json::parse(config.getSection("physics2d")), Json::parse(R"({"subSteps": 8})"));
    EXPECT_TRUE(config.getSection("maps").empty());
}

TEST_F(ContractServicesTest, ReadsSkipsAndRefusesTheStructsThatACallChains) {
    Fixture fixture(nullptr, {});
    const LogClient log = find<LogClient>(fixture.engine());
    std::mutex mutex;
    std::vector<std::pair<Log::Level, std::string>> lines;
    // clang-format off
    test::LogListener listener([&mutex, &lines](Log::Level level, std::string_view line) {
        const std::scoped_lock lock(mutex);
        lines.emplace_back(level, line);
    });
    // clang-format on

    HaylenCoreLogContext context = LogClient::Context::toC({.plugin = "maps", .next = nullptr});
    context.header.flags = HAYLEN_STRUCT_REQUIRED;
    log.write({.level = LogClient::Level::Warning, .message = "The map loaded.", .next = &context.header});
    const HaylenStruct unknown{.type = 12345, .flags = 0, .next = nullptr};
    log.write({.level = LogClient::Level::Info, .message = "The tiles loaded.", .next = &unknown});
    const HaylenStruct required{.type = 12345, .flags = HAYLEN_STRUCT_REQUIRED, .next = nullptr};
    EXPECT_EQ(resultOf([&] { log.write({.level = LogClient::Level::Info, .message = "The roads loaded.", .next = &required}); }), HAYLEN_RESULT_UNSUPPORTED);
    listener.stop();

    const auto holds = [&lines](Log::Level level, std::string_view text) { return std::ranges::any_of(lines, [level, text](const auto& line) { return line.first == level && line.second.find(text) != std::string::npos; }); };
    EXPECT_TRUE(holds(Log::Level::Warning, "[maps] The map loaded."));
    EXPECT_TRUE(holds(Log::Level::Info, "The tiles loaded."));
    EXPECT_FALSE(holds(Log::Level::Info, "The roads loaded."));
}

TEST_F(ContractServicesTest, HandsLinesAndZonesToTheSinksOfPluginsUntilTheirOwnerEnds) {
    Fixture fixture(nullptr, {});
    Engine& engine = fixture.engine();
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    const LogClient log = find<LogClient>(engine);
    const ProfilerClient profiler = find<ProfilerClient>(engine);
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});

    std::mutex mutex;
    std::vector<std::string> lines;
    std::vector<std::pair<std::string, std::uint32_t>> zones;
    // clang-format off
    log.addSink(ContractCallback::make<LogClient::Record>([&mutex, &lines](const LogClient::Record& record) {
        const std::scoped_lock lock(mutex);
        lines.emplace_back(record.message);
    }), {.owner = owner, .next = nullptr});
    profiler.addSink(ContractCallback::make<ProfilerClient::Zone>([&zones](const ProfilerClient::Zone& zone) {
        zones.emplace_back(zone.name, zone.depth);
    }), {.owner = owner, .next = nullptr});
    // clang-format on

    Log::info("The sinks hear this line.");
    profiler.beginZone("outer");
    profiler.beginZone("inner");
    profiler.endZone();
    profiler.endZone();
    EXPECT_EQ(resultOf([&] { profiler.endZone(); }), HAYLEN_RESULT_INVALID);

    lifetimes.end(owner);
    Log::info("The sinks no longer hear this line.");
    profiler.beginZone("after");
    profiler.endZone();

    const std::scoped_lock lock(mutex);
    const auto holds = [&lines](std::string_view text) { return std::ranges::any_of(lines, [text](const std::string& line) { return line.find(text) != std::string::npos; }); };
    EXPECT_TRUE(holds("The sinks hear this line."));
    EXPECT_FALSE(holds("The sinks no longer hear this line."));
    EXPECT_EQ(zones, (std::vector<std::pair<std::string, std::uint32_t>>{{"inner", 1U}, {"outer", 0U}}));
}

TEST_F(ContractServicesTest, HoldsTheStartOfTheAppUntilTheOwnerOfTheHoldEnds) {
    bool started = false;
    Holder* holder = nullptr;
    // clang-format off
    Fixture fixture([&started](Engine&) { started = true; }, [&holder](PluginSet& set) {
        auto made = std::make_unique<Holder>(0.0);
        holder = made.get();
        set.add(std::move(made));
    });
    // clang-format on
    fixture.frames(10);
    EXPECT_FALSE(started);

    ASSERT_NE(holder, nullptr);
    holder->release();
    fixture.frames(1);
    EXPECT_TRUE(started);
}

TEST_F(ContractServicesTest, StartsTheAppOnceAHoldPassesItsBoundAndSaysWhatItWaitedFor) {
    std::mutex mutex;
    std::vector<std::string> lines;
    // clang-format off
    test::LogListener listener([&mutex, &lines](Log::Level, std::string_view line) {
        const std::scoped_lock lock(mutex);
        lines.emplace_back(line);
    });
    // clang-format on
    bool started = false;
    // clang-format off
    Fixture fixture([&started](Engine&) { started = true; }, [](PluginSet& set) { set.add(std::make_unique<Holder>(0.5)); });
    // clang-format on
    fixture.frames(20);
    EXPECT_FALSE(started);

    fixture.frames(20);
    listener.stop();
    EXPECT_TRUE(started);
    EXPECT_TRUE(std::ranges::any_of(lines, [](const std::string& line) { return line.find("The start of the app waited as long as a hold allows for the save of the player, and the app starts without it.") != std::string::npos; }));
}

TEST_F(ContractServicesTest, TellsPluginsWhichFrameAndStageRunAndWhichFrameDrewLast) {
    Watcher* watcher = nullptr;
    // clang-format off
    Fixture fixture(nullptr, [&watcher](PluginSet& set) {
        auto made = std::make_unique<Watcher>();
        watcher = made.get();
        set.add(std::move(made));
    });
    // clang-format on
    ASSERT_NE(watcher, nullptr);
    const FramesClient frames = find<FramesClient>(fixture.engine());
    fixture.frames(2);

    const FramesClient::Marker between = frames.getMarker();
    EXPECT_EQ(watcher->seen.frame, between.frame);
    EXPECT_EQ(watcher->seen.stage, Names::intern(Stages::kUpdate));
    EXPECT_EQ(between.stage, 0U);
    EXPECT_EQ(between.drawn, between.frame);

    fixture.frames(1);
    EXPECT_EQ(frames.getMarker().frame, between.frame + 1);
}

TEST_F(ContractServicesTest, SavesTheSnapshotPartsOfPluginsUntilTheirOwnerEnds) {
    Fixture fixture(nullptr, {});
    Engine& engine = fixture.engine();
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    const SnapshotsClient snapshots = find<SnapshotsClient>(engine);
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    Gauge gauge;
    const HaylenHandle part = snapshots.add("test.gauge", gauge.getClient(), owner);

    gauge.value = 5;
    const std::uint64_t saved = snapshots.save(3);
    gauge.value = 8;
    snapshots.restore(3);
    EXPECT_EQ(gauge.value, 5);
    EXPECT_EQ(snapshots.getHash(3), saved);
    EXPECT_EQ(engine.getSnapshots().getHash(3), saved);
    EXPECT_EQ(resultOf([&] { snapshots.restore(4); }), HAYLEN_RESULT_NOT_FOUND);

    std::string hashes;
    snapshots.getHashes(3, HaylenSink{.write = &ContractServicesTest::collectHash, .user = &hashes});
    EXPECT_EQ(hashes, "test.gauge=5");

    snapshots.setResimulating(true);
    EXPECT_TRUE(engine.getSnapshots().isResimulating());
    snapshots.setResimulating(false);
    EXPECT_FALSE(snapshots.isResimulating());

    lifetimes.end(owner);
    EXPECT_EQ(engine.getSnapshots().size(), 0U);
    EXPECT_EQ(resultOf([&] { snapshots.remove(part); }), HAYLEN_RESULT_STALE);
}

TEST_F(ContractServicesTest, APluginPausesSlowsRestartsAndQuitsTheApp) {
    test::EngineFixture fixture({}, nullptr, {.arguments = {"--level", "castle"}});
    fixture.frames(1);
    Engine& engine = fixture.engine();
    const auto app = engine.getClient<AppClient>();

    std::vector<std::string> arguments;
    app.listArguments({.write = &ContractServicesTest::collectArgument, .user = &arguments});
    EXPECT_EQ(arguments, (std::vector<std::string>{"--level", "castle"}));

    app.setPaused(true);
    EXPECT_TRUE(engine.isPaused());
    app.setPaused(false);
    EXPECT_FALSE(app.isPaused());

    app.setTimeScale(0.5);
    EXPECT_DOUBLE_EQ(engine.getClock().getTimeScale(), 0.5);
    EXPECT_THROW(app.setTimeScale(std::numeric_limits<double>::quiet_NaN()), ContractError);

    app.restart();
    EXPECT_TRUE(engine.isRestartRequested());
    EXPECT_THROW(app.quit(256), ContractError);
    EXPECT_TRUE(engine.isRunning());
    app.quit(3);
    EXPECT_FALSE(engine.isRunning());
    EXPECT_EQ(engine.getExitStatus(), 3);
}

// A launch without any choice takes what a launch of a script without options takes.
TEST_F(ContractServicesTest, APluginLaunchesAnotherApp) {
    const test::TemporaryDirectory folder;
    const std::string path = folder.getPath().string();
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    const auto app = engine.getClient<AppClient>();
    EXPECT_FALSE(app.isLaunched());
    EXPECT_TRUE(app.hasNativeAccess());

    app.launch({.path = path});
    ASSERT_TRUE(engine.getLaunchRequest().has_value());
    EXPECT_TRUE(engine.getLaunchRequest()->nativeAccess);
    EXPECT_TRUE(engine.getLaunchRequest()->returnHold.escape);
    EXPECT_EQ(engine.getLaunchRequest()->returnOverlay.panel, platform::ReturnOverlayStyle{}.panel);

    app.launch({.path = path, .address = "https://example.com/garden.zip", .withholdNativeAccess = true, .returnHold = {.chosen = true, .back = true}});
    EXPECT_EQ(engine.getLaunchRequest()->address, "https://example.com/garden.zip");
    EXPECT_FALSE(engine.getLaunchRequest()->nativeAccess);
    EXPECT_FALSE(engine.getLaunchRequest()->returnHold.escape);
    EXPECT_TRUE(engine.getLaunchRequest()->returnHold.back);

    EXPECT_THROW(app.launch({.path = path + "/missing"}), ContractError);
    EXPECT_THROW(app.launch({.path = path, .address = "garden.zip"}), ContractError);
}

// The events that a plugin publishes every frame, which a plugin of C and a plugin of C++ hear and read through the type registry, allocate nothing once the frame repeats.
TEST_F(ContractServicesTest, AllocatesNothingForTheEventsOfPluginsThatRepeatEveryFrame) {
    Fixture fixture(nullptr, &ContractServicesTest::addCounter);
    Engine& engine = fixture.engine();
    const TypesClient types = find<TypesClient>(engine);
    const EventsClient events = find<EventsClient>(engine);
    const std::uint32_t ticked = types.find("c-counter.Ticked");
    const std::uint32_t count = types.findProperty(ticked, "count");
    std::int64_t last = 0;
    // clang-format off
    events.listen(ticked, ContractCallback::make<EventsClient::Delivery>([&types, count, &last](const EventsClient::Delivery& delivery) {
        last = types.read(delivery.event, count).getInteger();
    }), {.owner = test::Owners::make(engine), .priority = 0, .channel = "", .next = nullptr});
    // clang-format on
    fixture.frames(10);

    const test::AllocationTracker tracker;
    fixture.frames(30);
    EXPECT_EQ(tracker.getTotal(), 0U);

    void* self = nullptr;
    EXPECT_EQ(last, static_cast<std::int64_t>(getCounter(engine, self).getUpdates(self)));
}

} // namespace haylen::core
