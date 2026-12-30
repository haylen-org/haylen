# 🧬 Types

This guide explains the type registry: how a C++ type describes its properties and methods once, and how tools that work on any type read that description instead of describing the type again.

## What the registry is for

Three things need to work on objects that they know nothing about: a tween moves a property that a script names by a text, a save writes the properties of a node, and the inspector lists and changes them while the app runs. The registry answers them. A type tells it once which properties it has and how to read and write each one, and any tool then asks the registry by the name of the type and the name of the property.

Two words come back on this page. A descriptor is what the registry knows of one type. A variant is one value whose kind only shows while the program runs, such as a number, a text or a color.

## What the registry holds

The engine owns one `core::TypeRegistry`, which `Engine::getTypes()` returns. It holds a `core::TypeDescriptor` for every type that the engine, its plugins and the app register. A descriptor has:

- The name of the type, which is the name of its C++ class and of its Lua type alike, such as `Camera2D`.
- Its category, an `object` that lives in the app or an `event` that the event bus publishes.
- Its base, when it derives from another registered type.
- Its properties, each with the kind of its value, a getter and an optional setter, and its marks.
- Its methods, which the console calls.

A property holds one value of a `core::Variant`. The kinds of a value are `null`, `boolean`, `integer`, `number`, `string`, `vec2`, `vec3`, `vec4`, `quat`, `color`, `object`, `list`, `map` and `dvec3`, a point of 3D in 64 bits. An enum is an integer whose property knows the names of the enum through its `core::EnumNames` table. An object is a read-only reference to an object of a registered type, valid while the call that hands it out runs, and a pointer field that the variant writes points to a constant object. A property that refers to an object takes `null` for none. A `std::optional` field or getter is a nullable property, which reads `null` while it is empty and takes `null` to empty it. A `std::vector` field or getter of a type that a kind holds is a property of the kind `list`, such as the points of a curve in a `std::vector<math::Vec2>`, which reads as a list of those values and takes a list whose items are all of that kind. The method `getItemKind` of the property returns the kind of its items, such as `vec2`, so a tool that reads a saved scene or a table of a script knows what each item must be. The blackboard of an `ai::BehaviorTree` holds its values as variants too, so the tools that show variants show the blackboard of any tree.

## Registering a type

A type registers through a static method `describe` next to its class, which names its fields, getters, setters and methods by their member pointers, such as `&Spinner::getSpeed`. There are no macros and no generated code: the `core::TypeBuilder` turns each member pointer into a plain function that reads or writes the value.

```cpp
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

class Spinner final {
  public:
    [[nodiscard]] float getSpeed() const noexcept {
        return speed;
    }
    void setSpeed(float value) noexcept {
        speed = value;
    }
    void reverse() noexcept {
        speed = -speed;
    }

    static void describe(haylen::core::TypeBuilder<Spinner>& type) {
        type.name("Spinner")
            .property<&Spinner::getSpeed, &Spinner::setSpeed>("speed", {.flags = {.animate = true, .inspect = true}, .range = haylen::core::TypeDescriptor::Range{.min = -10.0, .max = 10.0}, .unit = "turns per second", .defaultValue = haylen::core::Variant::fromNumber(1.0), .group = "Motion", .hint = "How fast the spinner turns."})
            .field<&Spinner::center>("center", {.flags = {.serialize = true}})
            .method<&Spinner::reverse>("reverse");
    }

    haylen::math::Vec2 center{};
    haylen::core::LifetimeSource lifetime;

  private:
    float speed = 1.0F;
};
```

The member `lifetime` of the spinner tells others when it is gone, so what follows the spinner ends with it. The plugin or the application that owns the type registers it before anything uses it, usually in its `start`. Here `SpinnerPlugin` is a [plugin of C++](plugins.md#a-plugin-of-c) of the app, and the examples after this one run in its hooks, where `engine` is the engine and `spinner` a `Spinner` that the plugin holds:

```cpp
void SpinnerPlugin::start(haylen::core::Engine& engine) {
    engine.getTypes().add<Spinner>();
}
```

A field of a field, such as one value of the settings that an event carries, registers with `nested<&Event::settings, &Settings::textScale>("textScale")`. A type that derives from a registered type names it with `base<Base>()` and takes its properties and methods. A handle whose object may go away, such as a physics body, names the const member function that tells whether it is still usable with `validity<&Body3D::isValid>()`, and nothing reads such an object once it is not. The engine registers the types of its plugins this way, such as the bodies, joints and worlds of the 3D physics, which [the 3D physics guide](../3d/physics.md#bodies-in-the-type-registry) lists.

The registry refuses a name that does not start with an uppercase letter or holds anything but letters and digits, a name that another type of the engine or of a plugin has, a C++ type that is registered already, a base that is not registered yet and a property or method that the type or its bases declare twice. The types that scripts declare, such as their events and the values of their component types, have names apart from those of the engine and its plugins, so neither takes a name from the other.

## Marks of a property

| Mark | Meaning |
| --- | --- |
| `serialize` | Saved with the object, such as in the description of a node. |
| `animate` | Tweens animate it by its name, as [animating a property](#animating-a-property) shows. |
| `inspect` | The inspector shows it, and edits it when it holds a boolean, an integer, a number, a string, a vector, a rotation or a color and has a setter, as [inspecting an object](#inspecting-an-object) shows. |
| `asset` | Its text names an asset of the package, so [`NodeSerializer::save`](../2d/nodes.md#prefabs-and-descriptions) and the saves of components keep the reference `id:<id>` of an asset that has an [id](../content/loading.md#asset-ids). |

A property without a setter is read-only. A property marked `animate` has a setter, is never empty and holds a kind whose values travel, a number, an integer that is not an enum, a vector, a rotation, a color or a text, and the builder refuses any other. A number property may give a range with its step, which an editor offers as a slider, and a unit that people read next to the value. A text property may give its `choices`, the texts that it takes, which an editor offers as a list, and it refuses any other text.

A property may also give its default value, the value that a new object of the type starts with, the group of properties that tools show it in, such as `Motion`, and a hint, the sentence that tools show next to it, such as a tooltip. The builder checks the default against the kind of the property, its enum and its range, and an enum takes the name of one of its values as its default. A type whose default constructor makes a new object, such as the settings of a component, calls `defaults()` on its builder instead, which reads every property of a new object as its default, besides the properties that declare one and those that refer to objects, so no default repeats a value of the class. A handle that its default constructor leaves empty names the function without arguments that makes a new one with `defaults<Make>()`, as `Material3D` does with its `create`. Scripts read every one of them, and the names of the values of an enum, through [`types.describe`](../lua-api/types.md#typesdescribename).

## Reading and writing a property

A tool finds a property once by its name and keeps the property, so later reads and writes never look up a name:

```cpp
const haylen::core::TypeDescriptor& type = engine.getTypes().get<Spinner>();
const haylen::core::TypeDescriptor::Property* speed = type.findProperty("speed");
type.write(&spinner, *speed, haylen::core::Variant::fromNumber(2.5));
const double current = type.read(&spinner, *speed).getNumber();
```

The descriptor of the type of the object reads and writes the properties of its bases too, and turns the object into its base on the way. A write takes a value of the kind of the property, the name of a value of an enum, and a number for an integer property when the number has no fraction. Reading and writing a value of any kind but a string, a list and a map allocates nothing.

## Animating a property

A tween animates a property of a registered object by its name through `core::PropertyTrack::forProperty`, which finds the property once, of the type or of a base, and reads and writes it through the descriptor. The values travel as `core::VariantMath` mixes them, so numbers, integers, vectors, rotations, colors and texts animate alike. The lifetime of the object ends the tween, and so does an object that its type no longer finds usable, so a tween never writes into an object that is gone:

<!-- example
struct Spinner {
    haylen::core::LifetimeSource lifetime;
};
void example(haylen::core::Engine& engine, Spinner& spinner)
-->
```cpp
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TypeRegistry.hpp"

auto tween = std::make_shared<haylen::core::PropertyTween>(0.5F);
const haylen::core::TypeDescriptor& type = engine.getTypes().get<Spinner>();
tween->addTrack(haylen::core::PropertyTrack::forProperty(type, &spinner, "speed", spinner.lifetime.getLifetime(), haylen::core::TweenProperty::to(haylen::core::Variant::fromNumber(4.0))));
engine.getService<haylen::core::TweenManager>().add(tween);
```

A property that the type does not have, or does not mark `animate`, throws `std::invalid_argument` with `The type "<type>" has no property "<name>" that tweens animate.`. Scripts animate the properties of bound objects with [`haylen.tween`](../lua-api/tween.md).

## Inspecting an object

The debug plugin shows the objects that native code watches under the root `objects` of the inspector, next to the values of the scripts of the app, with the properties that their types mark `inspect`. An object stays there until its lifetime ends or `unwatch` takes it away:

<!-- example
struct Spinner {
    haylen::core::LifetimeSource lifetime;
};
void example(haylen::core::Engine& engine, Spinner& spinner)
-->
```cpp
#include "haylen/debug/DebugPlugin.hpp"

haylen::debug::DebugPlugin& debug = engine.getService<haylen::debug::DebugPlugin>();
debug.watch("spinner", spinner, spinner.lifetime.getLifetime());
```

The path `objects.spinner` lists the properties, sorted by name, and `set objects.spinner.speed 2` in the console sets one through its setter, with its checks. A vector and a rotation take their numbers apart by commas, such as `set objects.spinner.offset "0, 1.5, 0"`, and a color takes its four channels or its form `#AARRGGBB`. A root of a plugin that shows objects of registered types lists and edits them the same way through `debug::PropertyInspector`. The inspector window, the console commands `inspect` and `set` and [`debug.inspect`](../lua-api/debug.md#debuginspectpath) of scripts all reach the same objects. `debug::TypeInspector` holds them, and a C++ app without scripts has `objects` as its only root.

## Events

A type of the category `event` is something that the event bus publishes. The engine events are nested in the class that publishes them, such as `Engine::WindowResized`, and each one names its fields with `field`, so C++ listens by the type and scripts hear the same event by the name of the type with a lowercase first letter, such as `windowResized`, as one table of those fields:

```cpp
struct Scored {
    int points = 0;

    static void describe(haylen::core::TypeBuilder<Scored>& type) {
        type.name("Scored").category(haylen::core::TypeDescriptor::Category::Event).field<&Scored::points>("points");
    }
};

engine.getTypes().add<Scored>();
engine.getEvents().on<Scored>([](const Scored& score, haylen::core::EventBus::Event&) { haylen::core::Log::info("Scored {}.", score.points); });
engine.getEvents().emit(Scored{.points = 3});
```

A field of an event that holds a collection, such as the list of the touches of a gesture, stays a plain member of its own type, and the Lua binding of its context pushes the table of such an event itself.

### The bus from C++

C++ code publishes and listens on the same bus through `Engine::getEvents()`. C++ listens by that type and reads the value as it is, without converting anything. Besides `Engine::AppBackground`, the engine publishes events such as `SceneManager::SceneEntered`, `platform::System::BatteryChanged` and `assets::Manager::AssetLoaded`. Scripts hear an event of C++ by the name of its type with a lowercase first letter, as one table of the fields that its type registered. A `core::ConnectionScope` ends the listeners it holds when its owner is destroyed.

```cpp
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/TypeBuilder.hpp"

// The event of the app, which scripts hear as "levelFinished" with the table {level = 3} for the third level.
struct LevelFinished {
    int level = 0;

    static void describe(haylen::core::TypeBuilder<LevelFinished>& type) {
        type.name("LevelFinished").category(haylen::core::TypeDescriptor::Category::Event).field<&LevelFinished::level>("level");
    }
};

// The listener ends with the tracker, since the scope disconnects it.
class LevelTracker final {
  public:
    explicit LevelTracker(haylen::core::Engine& engine) : events(engine.getEvents()) {
        engine.getTypes().add<LevelFinished>();
        listeners.add(events.on<haylen::core::Engine::AppBackground>([this](const haylen::core::Engine::AppBackground&, haylen::core::EventBus::Event&) { ++backgroundVisits; }));
    }

    void finish(int level) {
        events.emit(LevelFinished{.level = level});
    }

  private:
    haylen::core::EventBus& events;
    haylen::core::ConnectionScope listeners;
    int backgroundVisits = 0;
};
```

The type registers before anything listens to it or publishes it, usually in the `start` of the plugin that owns it, and before scripts run, since a script that listens to a name that no type has declares an event of scripts under that name. Emitting an event to C++ listeners allocates nothing. The function `EventBus::post` queues an event from any thread with a copy of its value, and a scripting layer listens and publishes through the descriptor of an event with `on(type, handler)` and `emit(type, value)`. A plugin of any language registers its event types through the service `haylen.core.Types` of the [plugin contract](plugins.md#services), with the id of the plugin in front of the name, and scripts hear them by their event names, such as `events.on('maps.regionChanged', function(change) print(change.region) end)`.

## Lists and maps

A list holds values in order, and a map holds values by text keys, which it keeps in ascending byte order with no key twice. Both are values like the others, so a list holds lists and maps, and the same value passes from Lua to C++ to a plugin of C. They carry what a call hands over as it is, such as the parameters of a scene, where Lua passes a table: a table whose keys are 1 to its length becomes a list, a table whose keys are all strings becomes a map, and anything else is an error. A list and a map are immutable and shared by their copies, so copying one allocates nothing, and each one makes its C form once, so it crosses the plugin contract without a copy. A tween cannot travel between two lists or two maps, which have no value between two of their own.

A list or a map is a value that a call hands over, not a document. The data of files and of the bridge stay JSON, and the events of the bus carry neither JSON nor a list or a map, since each of their fields is a plain member that the type registry describes.

```cpp
const haylen::core::Variant parameters = haylen::core::Variant::fromMap({{"level", haylen::core::Variant::fromInteger(3)}, {"tags", haylen::core::Variant::fromList({haylen::core::Variant::fromString("fast")})}});
const haylen::core::Variant* level = parameters.find("level");
haylen::core::Log::info("Level {} with {} tags.", level->getInteger(), parameters.find("tags")->getList().size());
```

## Types of the UI

Every kind of UI node registers its C++ type when the UI plugin registers the kind, with the base type `Component`, which holds the properties every node shares, such as `visible`, `width` and `margin`. The type of a kind is named after its class, such as `Slider`, and holds its properties whose values a variant holds, so the inspector and a `core::PropertyTrack` reach `value` of a slider by its name. A write of a tool goes through the kind, which lays the node out again and puts the earlier value back when the node refuses the new one. The events of the nodes register as event types too, such as `ButtonClicked` and `SliderChanged`, with their fields, as the [UI guide](../ui/ui.md#properties-and-events-in-c) shows.

```cpp
haylen::ui::Component* slider = gui->find("volume");
const haylen::core::TypeDescriptor& type = slider->getKindDescriptor().getType();
auto tween = std::make_shared<haylen::core::PropertyTween>(0.5F);
tween->addTrack(haylen::core::PropertyTrack::forProperty(type, slider, "value", slider->getLifetime(), haylen::core::TweenProperty::to(haylen::core::Variant::fromNumber(8.0))));
engine.getService<haylen::core::TweenManager>().add(tween);
```

## Types without a C++ type

A scripting layer registers a type that has no C++ type with `TypeRegistry::add` and a `TypeDescriptor::Definition` whose `type` is null, and gives its properties readers and writers of its own. Each reader, writer and method receives the `context` of its access first, so one function serves every property of such a type.

## Types of plugins

A plugin of any language registers its types through the service `haylen.core.Types` of its engine, with a name that starts with the id of the plugin and a dot, such as `maps.MapView`, so the types of two plugins never meet. The definition lists the properties and the methods, and an object of `haylen.core.TypeAccessors` reads, writes and calls them with the object in `target` and each member by its place in the definition. The inspector, tweens by property and scripts then reach the type as they reach the types of the engine. An event type of a plugin is heard by scripts by its event name, such as `maps.regionChanged`, and the plugin publishes it with `Events.emit`.

```cpp
const std::array marks{static_cast<std::uint32_t>(haylen::core::TypesClient::Mark::Inspect), static_cast<std::uint32_t>(haylen::core::TypesClient::Mark::Animate)};
const std::array properties{haylen::core::TypesClient::Property::toC({.name = "zoom", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadWrite, .marks = marks, .unit = "", .range = {.min = 1.0, .max = 20.0, .step = 0.0, .next = nullptr}, .defaultValue = haylen::core::Variant::fromNumber(4.0), .group = "View", .hint = "How close the map shows its tiles.", .next = nullptr})};
const std::uint32_t mapView = types.add({.name = "maps.MapView", .category = haylen::core::TypesClient::Category::Object, .properties = properties, .methods = {}, .next = nullptr}, accessors);

// Any plugin reads a property of any registered type by its id, found once.
const std::uint32_t zoom = types.findProperty(mapView, "zoom");
const haylen::core::Variant value = types.read({.type = mapView, .pointer = &view}, zoom);
```

The function `Types.describe` tells everything that a registered type declares, so a tool or the binding of a language shows and converts its values without code for each type. The description holds the name, the base, the event name, the methods and the properties, and each property comes with its default, its marks, the values of its enum, its choices, the type of its object and the kind of the items of its list. It lists only what the type declares itself, so the reader follows `base` for the rest. The description belongs to the service until its next call:

```cpp
// Lists the fields of an event, such as "windowResized", as the binding of a language does once for each type.
std::vector<std::string> fields;
const haylen::core::TypesClient::Description event = types.describe(delivery.event.type);
for (const HaylenCoreTypesPropertyDescription& entry : event.properties) {
    const auto field = haylen::core::TypesClient::PropertyDescription::fromC(entry);
    fields.emplace_back(field.property.name);
}
```

The services `Types` and `Events` hand an object out as a `HaylenInstance`, the id of its type and its address, which stays valid for the call that hands it out. The value of an event that reaches a listener is read-only, so `Types.write` refuses it.

A property of the kind `object` and the arguments and results of a method refer to an object the same way, so a method of a plugin returns a node or a texture and a script receives the userdata that the rest of its module takes. In C the value has the kind `HAYLEN_VARIANT_INSTANCE` and holds the instance in `value.instance`, and in C++ `getObject` returns its address and the id of its type:

```cpp
// The scene of an event, whose name the plugin reads through the registry.
const haylen::core::Variant entered = types.read(delivery.event, sceneOfEvent);
const haylen::core::Variant::Object scene = entered.getObject();
const HaylenInstance instance{.type = *scene.typeId, .pointer = const_cast<void*>(scene.pointer)};
const std::string name = types.read(instance, sceneName).getString();
```

Three rules hold for such an object:

- It lasts for the call. Keep the handle of the object, such as the key of a node, and never its address.
- It changes only through `Types.write` and `Types.invoke`, whose setters and methods check it, and never through its address, also when a read handed it out.
- Nothing that keeps a value takes it. A list or a map with an object, and an object among the parameters of a scene, the values of a blackboard or the ends of a tween, fail with `invalid`.

An object whose type calls it gone fails with `stale`.

## From Lua

The module [`haylen.types`](../lua-api/types.md) lists the registered types and describes each one, so tools written in Lua, such as editors, work on any type of the app.
