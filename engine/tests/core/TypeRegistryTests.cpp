#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

class TypeRegistryTest : public ::testing::Test {
  public:
    enum class Mode : std::uint8_t {
        Idle,
        Running,
    };

  protected:
    // A base whose pointer differs from the pointer of the type that derives from it, since the first base of that type comes before it.
    class Label {
      public:
        virtual ~Label() = default;

        [[nodiscard]] const std::string& getText() const noexcept {
            return text;
        }
        void setText(std::string_view value) {
            text = value;
        }

        static void describe(TypeBuilder<Label>& type) {
            type.name("TestLabel").property<&Label::getText, &Label::setText>("text", {.flags = {.inspect = true}});
        }

      private:
        std::string text = "label";
    };

    // A type that no test registers, whose definition repeats a property of its base.
    class Echo final : public Label {
      public:
        [[nodiscard]] float getVolume() const noexcept {
            return volume;
        }
        void setVolume(float value) noexcept {
            volume = value;
        }

      private:
        float volume = 1.0F;
    };

    class Counter {
      public:
        virtual ~Counter() = default;

        std::int64_t count = 3;
    };

    struct Area {
        float width = 2.0F;
        float height = 1.0F;
    };

    class Marker final : public Counter, public Label {
      public:
        [[nodiscard]] float getZoom() const noexcept {
            return zoom;
        }
        void setZoom(float value) noexcept {
            zoom = value;
        }
        [[nodiscard]] Mode getMode() const noexcept {
            return mode;
        }
        void setMode(Mode value) noexcept {
            mode = value;
        }
        [[nodiscard]] bool isAlive() const noexcept {
            return alive;
        }
        [[nodiscard]] float scaled(float factor, std::int32_t times) const noexcept {
            return zoom * factor * static_cast<float>(times);
        }
        void kill() noexcept {
            alive = false;
        }

        // The enum of the mode has its names only after the fixture, so the description follows them.
        static void describe(TypeBuilder<Marker>& type);

        math::Vec2 position{1.0F, 2.0F};
        const Marker* target = nullptr;
        std::optional<float> limit;
        std::vector<math::Vec2> curve;
        Area area;

      private:
        float zoom = 1.0F;
        Mode mode = Mode::Idle;
        bool alive = true;
    };

    struct Resized {
        float width = 0.0F;
        float height = 0.0F;

        static void describe(TypeBuilder<Resized>& type) {
            type.name("TestResized").category(TypeDescriptor::Category::Event).field<&Resized::width>("width").field<&Resized::height>("height");
        }
    };

    // A type whose new objects hold the defaults of its properties, besides the limit, which declares its own.
    struct Gauge {
        float level = 0.25F;
        Mode mode = Mode::Running;
        std::string label = "fuel";
        const Label* source = nullptr;
        std::int64_t limit = 3;

        static void describe(TypeBuilder<Gauge>& type);
    };

    void SetUp() override {
        registry.add<Label>();
        registry.add<Marker>();
    }

    [[nodiscard]] const TypeDescriptor& marker() const {
        return registry.get<Marker>();
    }

    [[nodiscard]] const TypeDescriptor::Property& property(std::string_view name) const {
        const TypeDescriptor::Property* found = marker().findProperty(name);
        if (found == nullptr) {
            throw std::logic_error("The test type has no such property.");
        }

        return *found;
    }

    [[nodiscard]] static std::optional<Variant> defaultOf(const TypeDescriptor& type, std::string_view name) {
        const TypeDescriptor::Property* found = type.findProperty(name);
        if (found == nullptr) {
            throw std::logic_error("The test type has no such property.");
        }

        return found->getDefaultValue();
    }

    [[nodiscard]] static std::string messageOf(const auto& action) {
        try {
            action();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    TypeRegistry registry;
};

template <> struct EnumNames<TypeRegistryTest::Mode> : EnumTable<TypeRegistryTest::Mode> {
    static constexpr std::array<Entry, 2> kNames{{{"idle", Value::Idle}, {"running", Value::Running}}};
};

void TypeRegistryTest::Marker::describe(TypeBuilder<Marker>& type) {
    // clang-format off
    type.name("TestMarker")
        .base<Label>()
        .validity<&Marker::isAlive>()
        .field<&Marker::position>("position", {.flags = {.serialize = true, .animate = true}, .unit = "meters"})
        .field<&Marker::count>("count")
        .field<&Marker::target>("target")
    .field<&Marker::limit>("limit")
    .field<&Marker::curve>("curve")
    .nested<&Marker::area, &Area::width>("width")
        .property<&Marker::getZoom, &Marker::setZoom>("zoom", {.flags = {.animate = true, .inspect = true}, .range = TypeDescriptor::Range{.min = 0.5, .max = 4.0, .step = 0.5}, .defaultValue = Variant::fromInteger(1), .group = "View", .hint = "How close the marker shows its area."})
        .property<&Marker::getMode, &Marker::setMode>("mode", {.defaultValue = Variant::fromString("running")})
        .property<&Marker::isAlive>("alive")
        .method<&Marker::scaled>("scaled")
        .method<&Marker::kill>("kill");
    // clang-format on
}

void TypeRegistryTest::Gauge::describe(TypeBuilder<Gauge>& type) {
    type.name("TestGauge").defaults().field<&Gauge::level>("level").field<&Gauge::mode>("mode").field<&Gauge::label>("label").field<&Gauge::source>("source").field<&Gauge::limit>("limit", {.defaultValue = Variant::fromInteger(5)});
}

TEST_F(TypeRegistryTest, DescribesFieldsPropertiesAndMethods) {
    const TypeDescriptor& type = marker();
    EXPECT_EQ(type.getName(), "TestMarker");
    EXPECT_EQ(type.getCategory(), TypeDescriptor::Category::Object);
    EXPECT_TRUE(type.getEventName().empty());
    ASSERT_NE(type.getBase(), nullptr);
    EXPECT_EQ(type.getBase()->getName(), "TestLabel");
    EXPECT_EQ(type.getProperties().size(), 9U);
    EXPECT_EQ(type.getMethods().size(), 2U);

    EXPECT_EQ(property("position").getKind(), Variant::Kind::Vec2);
    EXPECT_EQ(property("position").getFlags(), (TypeDescriptor::Flags{.serialize = true, .animate = true}));
    EXPECT_EQ(property("position").getUnit(), "meters");
    EXPECT_EQ(property("count").getKind(), Variant::Kind::Integer);
    EXPECT_EQ(property("target").getKind(), Variant::Kind::Object);
    EXPECT_EQ(property("target").getObjectType(), &typeid(Marker));
    EXPECT_EQ(property("zoom").getKind(), Variant::Kind::Number);
    EXPECT_EQ(property("limit").getKind(), Variant::Kind::Number);
    EXPECT_TRUE(property("limit").isNullable());
    EXPECT_EQ(property("curve").getKind(), Variant::Kind::List);
    EXPECT_EQ(property("curve").getItemKind(), Variant::Kind::Vec2);
    EXPECT_FALSE(property("position").getItemKind().has_value());
    EXPECT_FALSE(property("zoom").isNullable());
    EXPECT_EQ(property("zoom").getRange(), (TypeDescriptor::Range{.min = 0.5, .max = 4.0, .step = 0.5}));
    EXPECT_TRUE(property("mode").isEnum());
    EXPECT_EQ(property("mode").getEnumName(1), "running");
    EXPECT_EQ(property("mode").findEnumValue("idle"), 0);
    EXPECT_EQ(property("mode").getEnumNames(), (std::vector<std::string_view>{"idle", "running"}));
    EXPECT_TRUE(property("zoom").getEnumNames().empty());

    // A default takes the form that a read of its property gives, a number for a number and the value of an enum for its name.
    EXPECT_EQ(property("zoom").getDefaultValue(), Variant::fromNumber(1.0));
    EXPECT_EQ(property("mode").getDefaultValue(), Variant::fromInteger(1));
    EXPECT_FALSE(property("position").getDefaultValue().has_value());
    EXPECT_EQ(property("zoom").getGroup(), "View");
    EXPECT_EQ(property("zoom").getHint(), "How close the marker shows its area.");
    EXPECT_TRUE(property("mode").getGroup().empty());
    EXPECT_TRUE(property("alive").isReadOnly());
    EXPECT_FALSE(property("zoom").isReadOnly());
    EXPECT_EQ(&property("text").getOwner(), &registry.get<Label>());
}

TEST_F(TypeRegistryTest, TakesTheDefaultsOfTheValuesOfANewObject) {
    registry.add<Gauge>();
    const TypeDescriptor& gauge = registry.get<Gauge>();
    EXPECT_EQ(defaultOf(gauge, "level"), Variant::fromNumber(0.25));
    EXPECT_EQ(defaultOf(gauge, "mode"), Variant::fromInteger(1));
    EXPECT_EQ(defaultOf(gauge, "label"), Variant::fromString("fuel"));
    EXPECT_EQ(defaultOf(gauge, "limit"), Variant::fromInteger(5));
    EXPECT_FALSE(defaultOf(gauge, "source").has_value());
}

TEST_F(TypeRegistryTest, ReadsAndWritesThroughTheDescriptor) {
    Marker object;
    const TypeDescriptor& type = marker();
    type.write(&object, property("zoom"), Variant::fromInteger(2));
    EXPECT_EQ(object.getZoom(), 2.0F);
    EXPECT_EQ(type.read(&object, property("zoom")), Variant::fromNumber(2.0));

    type.write(&object, property("count"), Variant::fromNumber(8.0));
    EXPECT_EQ(object.count, 8);
    type.write(&object, property("mode"), Variant::fromString("running"));
    EXPECT_EQ(object.getMode(), Mode::Running);
    EXPECT_EQ(type.read(&object, property("mode")), Variant::fromInteger(1));

    type.write(&object, property("position"), Variant::fromVec2({5.0F, 6.0F}));
    EXPECT_EQ(object.position, (math::Vec2{5.0F, 6.0F}));

    Marker other;
    type.write(&object, property("target"), Variant::of(&other));
    EXPECT_EQ(object.target, &other);
    EXPECT_EQ(type.read(&object, property("target")).to<const Marker*>(), &other);

    EXPECT_TRUE(type.read(&object, property("limit")).isNil());
    type.write(&object, property("limit"), Variant::fromNumber(5.0));
    EXPECT_EQ(object.limit, 5.0F);
    type.write(&object, property("limit"), Variant());
    EXPECT_FALSE(object.limit.has_value());

    type.write(&object, property("curve"), Variant::fromList({Variant::fromVec2({0.0F, 1.0F}), Variant::fromVec2({0.5F, 0.8F})}));
    EXPECT_EQ(object.curve, (std::vector<math::Vec2>{{0.0F, 1.0F}, {0.5F, 0.8F}}));
    EXPECT_EQ(type.read(&object, property("curve")).getList()[1], Variant::fromVec2({0.5F, 0.8F}));

    type.write(&object, property("width"), Variant::fromNumber(6.0));
    EXPECT_EQ(object.area.width, 6.0F);
    EXPECT_EQ(type.read(&object, property("width")), Variant::fromNumber(6.0));

    const TypeDescriptor::Method* scaled = type.findMethod("scaled");
    ASSERT_NE(scaled, nullptr);
    const std::array<Variant, 2> arguments{Variant::fromNumber(3.0), Variant::fromInteger(2)};
    EXPECT_EQ(type.invoke(&object, *scaled, arguments), Variant::fromNumber(12.0));
}

// The base of the type lies after another base in the object, so its properties read through the pointer that the conversion to the base gives.
TEST_F(TypeRegistryTest, ReachesThePropertiesOfABaseThroughTheDerivedType) {
    Marker object;
    object.setText("start");
    const TypeDescriptor& type = marker();
    EXPECT_TRUE(type.isA(registry.get<Label>()));
    EXPECT_FALSE(registry.get<Label>().isA(type));
    EXPECT_EQ(type.read(&object, property("text")), Variant::fromString("start"));

    type.write(&object, property("text"), Variant::fromString("changed"));
    EXPECT_EQ(object.getText(), "changed");
    EXPECT_EQ(object.count, 3);
}

TEST_F(TypeRegistryTest, FindsTypesByTypeNameAndEventName) {
    const TypeDescriptor& event = registry.add<Resized>();
    EXPECT_EQ(event.getEventName(), "testResized");
    EXPECT_EQ(registry.findEvent("testResized"), &event);
    EXPECT_EQ(registry.find("TestResized"), &event);
    EXPECT_EQ(registry.find<Resized>(), &event);
    EXPECT_EQ(registry.find(typeid(Resized)), &event);
    EXPECT_EQ(&registry.at(event.getId()), &event);
    EXPECT_EQ(registry.size(), 3U);
    EXPECT_EQ(registry.findEvent("TestResized"), nullptr);
    EXPECT_EQ(registry.find("Missing"), nullptr);

    const Resized resized{.width = 640.0F, .height = 480.0F};
    const TypeDescriptor::Property* height = event.findProperty("height");
    ASSERT_NE(height, nullptr);
    EXPECT_EQ(event.read(&resized, *height), Variant::fromNumber(480.0));
}

// The names of what scripts declare stand apart, so a type that the engine gains later never collides with one of an app, whichever registers first.
TEST_F(TypeRegistryTest, KeepsTheTypesOfScriptsApartFromThoseOfTheEngine) {
    const auto declare = [this](std::string name) -> const TypeDescriptor& { return registry.add(TypeDescriptor::Definition{.name = std::move(name), .category = TypeDescriptor::Category::Event, .origin = TypeDescriptor::Origin::Script}); };
    const TypeDescriptor& early = declare("TestResized");
    const TypeDescriptor& native = registry.add<Resized>();
    EXPECT_EQ(registry.find("TestResized"), &native);
    EXPECT_EQ(registry.findScripted("TestResized"), &early);
    EXPECT_EQ(registry.findEvent("testResized"), &early);
    EXPECT_EQ(registry.findEvent("haylen.testResized"), &native);

    // An event of the name of a type that is no event is the one of the script.
    const TypeDescriptor& marker = declare("TestMarker");
    EXPECT_EQ(registry.findEvent("testMarker"), &marker);
    EXPECT_EQ(registry.find("TestMarker"), registry.find<Marker>());
    EXPECT_EQ(registry.findEvent("haylen.testMarker"), nullptr);
    EXPECT_EQ(messageOf([&declare] { declare("TestMarker"); }), "The type \"TestMarker\" is registered already.");
}

TEST_F(TypeRegistryTest, RefusesTypesThatCannotRegister) {
    EXPECT_EQ(messageOf([this] { registry.add<Marker>(); }), "The type \"TestMarker\" is registered already.");
    const std::string_view refusal = "is not the name of a type. Name a type after its C++ class, such as \"Camera2D\", with the id of its plugin and a dot in front for the type of a plugin, such as \"maps.MapView\".";
    EXPECT_EQ(messageOf([this] { registry.add(TypeDescriptor::Definition{.name = "lowercase"}); }), std::format("The name \"lowercase\" {}", refusal));
    EXPECT_EQ(messageOf([this] { registry.add(TypeDescriptor::Definition{.name = "Maps.MapView"}); }), std::format("The name \"Maps.MapView\" {}", refusal));
    EXPECT_EQ(messageOf([this] { registry.add(TypeDescriptor::Definition{.name = "maps.mapView"}); }), std::format("The name \"maps.mapView\" {}", refusal));
    EXPECT_EQ(registry.add(TypeDescriptor::Definition{.name = "maps-2.Moved", .category = TypeDescriptor::Category::Event}).getEventName(), "maps-2.moved");
    EXPECT_EQ(messageOf([this] { registry.add(TypeDescriptor::Definition{.name = "Other", .type = &typeid(Marker)}); }), "The C++ type of \"Other\" is registered already under another name.");
    EXPECT_EQ(messageOf([this] { static_cast<void>(registry.get<Resized>()); }), "A type was used before it was registered. Register every type in the start of the plugin or the application that owns it.");

    TypeRegistry empty;
    EXPECT_EQ(messageOf([&empty] { empty.add<Marker>(); }), "The base of \"TestMarker\" is not registered. Register a base before the types that derive from it.");

    TypeBuilder<Echo> repeated;
    repeated.name("Repeated").base<Label>().property<&Echo::getVolume, &Echo::setVolume>("text");
    EXPECT_EQ(messageOf([this, &repeated] { registry.add(repeated.take()); }), "The type \"Repeated\" or one of its bases declares the property \"text\" twice.");

    TypeBuilder<Echo> moving;
    EXPECT_EQ(messageOf([&moving] { moving.property<&Echo::getVolume>("volume", {.flags = {.animate = true}}); }), "The property \"volume\" cannot be marked to animate. Only a property with a setter that always holds a number, an integer that is not an enum, a vector, a rotation, a color or a text animates.");

    TypeBuilder<Marker> defaults;
    EXPECT_EQ(messageOf([&defaults] { defaults.property<&Marker::getZoom, &Marker::setZoom>("zoom", {.defaultValue = Variant::fromString("far")}); }), "The default value of the property \"zoom\" holds a value of the kind \"string\", and the property holds values of the kind \"number\".");
    EXPECT_EQ(messageOf([&defaults] { defaults.property<&Marker::getZoom, &Marker::setZoom>("zoom", {.range = TypeDescriptor::Range{.min = 0.5, .max = 4.0}, .defaultValue = Variant::fromNumber(8.0)}); }), "The default value 8 of the property \"zoom\" lies outside its range, from 0.5 to 4.");
    EXPECT_EQ(messageOf([&defaults] { defaults.property<&Marker::getMode, &Marker::setMode>("mode", {.defaultValue = Variant::fromString("flying")}); }), "The default value \"flying\" of the property \"mode\" names no value of its enum.");
    EXPECT_EQ(messageOf([&defaults] { defaults.property<&Marker::getMode, &Marker::setMode>("mode", {.defaultValue = Variant::fromInteger(7)}); }), "The default value 7 of the property \"mode\" is no value of its enum.");
    EXPECT_EQ(messageOf([&defaults] { defaults.property<&Marker::getZoom, &Marker::setZoom>("zoom", {.defaultValue = Variant()}); }), "The default value of the property \"zoom\" holds a value of the kind \"null\", and the property holds values of the kind \"number\".");
}

TEST_F(TypeRegistryTest, RefusesValuesAndObjectsThatAPropertyCannotTake) {
    Marker object;
    const TypeDescriptor& type = marker();
    EXPECT_EQ(messageOf([&] { type.write(&object, property("zoom"), Variant()); }), "The property \"zoom\" of \"TestMarker\" takes a value of the kind \"number\", not \"null\".");
    EXPECT_EQ(messageOf([&] { type.write(&object, property("zoom"), Variant::fromString("wide")); }), "The property \"zoom\" of \"TestMarker\" takes a value of the kind \"number\", not \"string\".");
    EXPECT_EQ(messageOf([&] { type.write(&object, property("count"), Variant::fromNumber(1.5)); }), "The property \"count\" of \"TestMarker\" takes a whole number.");
    EXPECT_EQ(messageOf([&] { type.write(&object, property("mode"), Variant::fromString("flying")); }), "The property \"mode\" of \"TestMarker\" has no value named \"flying\".");
    EXPECT_EQ(messageOf([&] { type.write(&object, property("alive"), Variant::fromBool(false)); }), "The property \"alive\" of \"TestMarker\" is read-only.");
    EXPECT_EQ(messageOf([&] { type.write(&object, property("target"), Variant::fromObject({.type = &typeid(Label), .pointer = &object})); }), "The property \"target\" of \"TestMarker\" takes an object of another type.");
    const TypeDescriptor::Method* scaled = type.findMethod("scaled");
    ASSERT_NE(scaled, nullptr);
    EXPECT_EQ(messageOf([&] { static_cast<void>(type.invoke(&object, *scaled, {})); }), "The method \"scaled\" of \"TestMarker\" takes 2 arguments, not 0.");
    EXPECT_EQ(messageOf([&] { static_cast<void>(registry.get<Label>().read(&object, property("zoom"))); }), "The type \"TestLabel\" does not have the members of \"TestMarker\".");

    object.kill();
    EXPECT_FALSE(type.isValid(&object));
    EXPECT_EQ(messageOf([&] { static_cast<void>(type.read(&object, property("zoom"))); }), "The object of the type \"TestMarker\" is no longer usable.");
}

// Tools read and write the properties of many objects every frame, such as tweens and the inspector.
TEST_F(TypeRegistryTest, ReadsAndWritesValuesWithoutAllocating) {
    Marker object;
    const TypeDescriptor& type = marker();
    const TypeDescriptor::Property& zoom = property("zoom");
    const TypeDescriptor::Property& position = property("position");

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 100; ++frame) {
        const float step = static_cast<float>(frame);
        type.write(&object, zoom, Variant::fromNumber(step));
        type.write(&object, position, Variant::fromVec2({step, step}));
        static_cast<void>(type.read(&object, zoom));
        static_cast<void>(type.read(&object, position));
        static_cast<void>(registry.find<Marker>());
        static_cast<void>(registry.find("TestMarker"));
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(object.position, (math::Vec2{99.0F, 99.0F}));
}

} // namespace haylen::core
