# 📜 Plugin contract

This page explains the plugin contract: the C boundary that every plugin and the engine meet at, the description in JSON that the boundary comes from, the layers that the tooling generates from it, the rules every entry follows and how its version grows. The [reference of the contract](../reference/contract.md) lists every service, interface, enum and struct that the description holds.

## What the contract is

A plugin talks to the engine, and to other plugins, only through services. A service is a table of C function pointers with an object that the functions receive first, so a plugin written in C, C++, Rust, Swift or any language that calls C reaches it, and a plugin that ships as a prebuilt binary keeps working with every engine of the same contract version. The contract has these parts:

- The boundary header `engine/include/haylen/contract/HaylenContract.h`, written by hand in C11, holds what every service shares: the value types, the results, the errors, the callbacks, the sinks, the objects, the owners, the header of every struct, the definition that a plugin hands to the kernel and `HAYLEN_PLUGIN_EXPORT`, which every declaration of the entry `haylen_plugin_<id>` of a plugin carries, so the library that holds the entry exports it whichever symbols its build hides.
- The description in `engine/contract/`, one JSON file for each context of the engine, such as `core.json`, lists the services, interfaces, enums and structs of that context with the documentation of each one. The schema `tools/haylen/schemas/contract.schema.json` describes every key.
- The protocol of tool extensions in `engine/contract/tooling.json` lists the messages that the tooling and the [tool extensions](extensions.md) of plugins write each other, one JSON object per line, and the kinds of tasks with the JSON Schema of the request and the result of each. The schema `tools/haylen/schemas/tooling.schema.json` describes its keys, and a change of it grows the version of the contract like a change of a context.
- The generated C headers in `engine/include/haylen/contract/c/`, one for each context, such as `HaylenCore.h`, hold the tables, the structs and the enums of the description, and `HaylenContractVersion.h` holds the version. The source that fills the definition of a plugin includes `HaylenContractVersion.h` itself, since no other header does: the number grows with every change of the contract, and only the sources that read it compile again for it. The CMake package of an installed SDK gives the digest of its headers to every compile of a project, so a plugin that takes an SDK with other headers compiles all of its sources again.
- The generated C++ layer in the folder of each context under `engine/include/haylen/`, such as `haylen/core/LogClient.hpp` and `haylen/core/LogProvider.hpp`, holds a client that calls a table and a provider that fills one for every service and interface. A context of one dimension lies in the folder of its dimension, so the layers of `procedural2d` lie in `haylen/2d/procedural/` and its C header is `HaylenProcedural2D.h`, and `tiled` lies in `haylen/2d/tiled/`, since Tiled maps are 2D by nature.
- The context `lua` of the Lua layer, whose description sets `"layer": "lua"`, writes its C header and its C++ layer into `engine/lua/include/` instead, such as `haylen/contract/c/HaylenLua.h` and `haylen/lua/ModulesClient.hpp`, since the core never names Lua and only an app that runs Lua links the Lua layer.

The generated files live in the repository next to the description. They are the one kind of code that a tool writes into the repository, so every reader, editor and build sees the exact code that plugins compile against, and nobody edits them by hand.

## The description

A file of the description names its context and lists its entries. A service is `singleton`, which one plugin provides, or `registry`, which many plugins provide under one name. An interface is a table that a plugin hands over as a value, such as a painter that a service calls back. Every function names the thread it runs on and the results it fails with.

```json
{
  "context": "core",
  "documentation": "The services of the kernel, which every plugin reaches and none removes.",
  "services": [
    {
      "name": "Memory",
      "kind": "singleton",
      "documentation": "The accounting of the memory that plugins allocate themselves.",
      "lua": {"reason": "Plugins of C and C++ track the memory that they allocate themselves, while the Lua state counts the memory of scripts, which `debug.stats` shows."},
      "structs": [
        {
          "name": "Usage",
          "documentation": "The memory of one category.",
          "fields": [
            {"name": "bytes", "type": "i64", "documentation": "The bytes in use now."},
            {"name": "peak", "type": "i64", "documentation": "The most bytes in use at once."}
          ]
        }
      ],
      "functions": [
        {
          "name": "getUsage",
          "documentation": "Returns the memory of a category.",
          "thread": "any",
          "errors": ["notFound"],
          "parameters": [{"name": "category", "type": "name", "documentation": "The category."}],
          "returns": {"type": "struct<Usage>", "documentation": "The memory of the category."}
        }
      ]
    }
  ]
}
```

The key `luaModules` of a context names the Lua modules that bind the context through its generated clients, such as `"luaModules": ["haylen.events", "haylen.types"]` of `core.json`. No two contexts name one module, and these modules take the verbs of the Lua API, as the [API policy](api-policy.md#the-verbs-of-the-lua-api) lists them.

Every service and interface says how scripts reach it in the key `lua`: the Lua module that binds what it offers, such as `{"module": "haylen.storage"}`, `{"module": "haylen.plugins"}` for what the plugin file of a Lua plugin provides, wraps or contributes to, or in `reason` the sentence that says why the entry stays out of Lua, such as a function that any thread calls, where Lua never runs. An interface whose objects the engine hands to scripts, which call them and implement none, says why in `called` instead, such as the `haylen.core.ProcessModeSource` that a plugin in front of the timers receives as the `parent` of a timer. The generator writes its client and no provider, and a script that gives a table for such an object gets that sentence. An interface with a function `release` never stays out of Lua when scripts receive its objects, since whoever receives one has to release it. The reference page shows it under each entry, and the tests `ContractTest` of `tools/tests/repository/test_contract.py` fail on an entry without the key, or with a module that the Lua layer does not install, and name the entry.

A service whose provider a platform may lack, such as the fonts of the system, says why in the key `absent`, a sentence that its client answers with where no plugin provides it. A function of its client that can fail throws `core::ContractError` with `unsupported` and that sentence, and a function that cannot fail returns at once, with a value-initialized result when it returns one. The reference shows the sentence under the service, and a service without the key keeps a client that calls its table.

```json
{
  "name": "SystemFonts",
  "kind": "singleton",
  "documentation": "The fonts of the system, which draw what the fonts of an app lack.",
  "absent": "This platform has no fonts of the system for apps.",
  "functions": []
}
```

A service that the engine takes from the process before the plugins of an engine start, such as the window, says so with `"scope": "process"`. The generator lists these services in `core::ProcessServices`, and the plugin set refuses a plugin of an engine that provides or wraps one, as [services of the process](../core/plugins.md#services-of-the-process) describes. The reference says it under the service.

A struct that answers a call says in the key `failure` how it answers one that failed, by the names of its fields, so the Lua layer turns a promise that rejects into that answer. The key `message` names the text that takes the sentence of the failure, `code` the text that takes its code, `state` the enum with the state of the call and `states` its values that mean a failure, where the code of the failure picks the state of the same name and the first one stands for every other code. The key `data` names the field that takes the value of the same name from the data of the failure. A struct that holds such an answer in one of its fields names that field in `answer` alone.

```json
{
  "name": "SignIn",
  "documentation": "How a sign-in ended.",
  "failure": {"state": "outcome", "states": ["failed", "cancelled"], "message": "message"},
  "fields": [
    {"name": "outcome", "type": "enum<Outcome>", "documentation": "How the sign-in ended."},
    {"name": "message", "type": "string", "documentation": "The sentence of a sign-in that failed."}
  ]
}
```

The threads are `frame`, the thread of the frames, `any`, `worker`, a thread of the task pool, and `realtime`, a thread that neither allocates nor locks, such as the one of the audio device. The errors are the results of `HaylenContract.h` by their names: `invalid`, `notFound`, `unsupported`, `denied`, `cancelled`, `timeout`, `stale`, `wrongThread`, `outOfMemory`, `failed` and `waiting`, which a call answers where the platform cannot wait for what it needs, such as the bytes of a file of the network on a page, so the caller tries again once they arrived.

A plugin may free an object as soon as its entry left a registry, also when workers call that object, such as a decoder of images. The function `remove`, and the end of an owner, return once the calls that already ran inside the object ended, and no call starts after that. Work that waited for the object fails with a sentence that says that it left. This holds for asset types, converters, the decoders of sounds, images and videos, the formats of fonts and vector images, the readers of glTF extensions, the backends of navigation and of 3D physics and the booleans of meshes. A function that a worker calls therefore never waits for the frame thread, which may be waiting for that function. An object whose interface has `release`, such as a mounted package, leaves through that function instead.

## Value kinds

Every field, parameter and return names one kind. A type of the same holder or context is named alone, such as `struct<Usage>`, and a type of another holder by its holder, such as `struct<Plugins.Info>`.

| Kind | C form | C++ form |
| --- | --- | --- |
| `bool`, `i32`, `u32`, `i64`, `u64`, `f32`, `f64` | `bool`, `int32_t`, `uint32_t`, `int64_t`, `uint64_t`, `float`, `double` | The same types. |
| `char` | `uint32_t`, a code point of Unicode, `0` for none | `char32_t` |
| `string` | `HaylenString`, a pointer and a size in UTF-8 | `std::string_view` |
| `bytes` | `HaylenBytes` | `std::span<const std::byte>` |
| `name` | `HaylenName`, a name that the kernel interns | `HaylenName` |
| `vec2`, `vec3`, `vec4`, `dvec3`, `quat`, `mat3`, `mat4`, `rect`, `color`, `transform2d`, `box3d` | `HaylenVec2` and the other math types | `math::Vec2` and the other math types |
| `variant` | `HaylenVariant`, one value of a kind of `HaylenVariantKind`, with the borrowed items of a list and the borrowed keys and values of a map, which the receiver may keep a copy of, so it never holds an object | `core::Variant` |
| `callVariant` | `HaylenVariant`, a value that lasts for the call and so also holds an object of a registered type as `HAYLEN_VARIANT_INSTANCE`, which the reads, writes and calls of the type registry take | `core::Variant` |
| `view` | `varn_dataview*`, memory that every language shares | `varn_dataview*` |
| `owner` | `HaylenOwner`, the lifetime that ends what a plugin registered | `HaylenOwner` |
| `instance` | `HaylenInstance`, an object of a registered type that a call hands out for its duration | `HaylenInstance` |
| `kernel` | `const HaylenKernel*`, the services of a scope, such as the engine of an app that a language runtime runs, which only a parameter of a function of an entry that stays out of Lua takes | `const HaylenKernel*` |
| `handle<T>` | `HaylenHandle`, which detects a destroyed object | `HaylenHandle` |
| `enum<E>` | `uint32_t` | The nested enum class of the client |
| `struct<S>` | The struct of the C header, by pointer in parameters | The nested struct of the client |
| `object<I>` | `HaylenObject`, a table and its object | The client of the interface |
| `callback<S>` | `HaylenCallback`, which receives a struct | `HaylenCallback` |
| `sink<S>` | `HaylenSink`, which a function writes items into | `HaylenSink` |
| `list<T>` | A pointer and a count | `std::span<const T>` |
| `mutableList<T>` | A pointer and a count, whose items the call changes in place, such as the glyphs that an effect of rich text moves in every frame, which an entry that stays out of Lua alone takes | `std::span<T>` |

A function that takes an owner, as an argument or in its options, lists `stale` in its errors, because a call whose owner has ended fails with it. The provider reads the owner before it changes anything, so a refused call leaves nothing behind.

A function named `add`, `add` with a word, `listen` or `replace` that takes an owner is a registration, and its key `registration` says what the registration belongs to:

- With `object`, it belongs to the object whose handle is the first parameter, such as a joint of a physics world. It ends with that object or with its owner, whichever ends first, so the owner `0` stands for the life of the object.
- With `service`, only its owner ends it, such as an asset type or a painter. The provider refuses the owner `0` with `invalid`, so nothing stays by mistake until the process ends. A plugin of C++ passes `getOwner()`, and a plugin of any language makes an owner with `Lifetimes.create`.

The handle of a registration serves only a caller that ends it earlier, so every other caller drops it.

```json
{"name": "add", "registration": "service", "documentation": "Adds a painter under an owner, whose end removes it."}
```

An object that may be missing carries the key `optional` with `true` on its field, its parameter or its return, and the reference writes `or none` after its type. A missing object is a `HaylenObject` without a table in C, a client whose `isPresent` answers `false` in C++ and `nil` in Lua. Every other object is always there, so a script that gives `nil` for one gets an error that names the function with the argument or the field. The generated provider refuses a call without one in the same way, in an argument, in a field of a struct or in an item of a list: the call fails with `invalid` and a sentence that names the argument before the provider runs, and the callbacks and the objects that the call hands over are released, so no provider checks its objects by hand. A function that takes such an object therefore lists `invalid` in its errors, while a function without errors does nothing for a call without it. The generated client checks what a call answers in the same way: a call that succeeds without an object that it has to return, or without one in a field of the struct that it returns, throws a `core::ContractError` with the result `failed` and a sentence that names the interface, the function and the object. A function that returns such an object therefore always lists an error, while one that cannot fail marks its object as `optional`.

```json
{
  "name": "find",
  "documentation": "Finds the handler of a method, or none for a method that no handler answers.",
  "thread": "frame",
  "errors": [],
  "parameters": [{"name": "method", "type": "string", "documentation": "The method."}],
  "returns": {"type": "object<BridgeHandler>", "optional": true, "documentation": "The handler."}
}
```

A function of an interface or of a service that a provider may leave out carries the key `optional`, which says what a call of it does then:

- With `answers`, the call answers that value: a boolean, a number, a name of the enum, or `null` for the empty value of any other kind and for a function that returns nothing. A function that returns something also says in `documentation` what an app sees then, since the value alone does not tell what the engine draws or keeps.
- With `fails`, the call fails with `unsupported` and that sentence.

```json
{
  "name": "Painter",
  "documentation": "Paints strokes.",
  "requiresOne": [["drawOutline", "fillArea"]],
  "together": [["save", "restore"]],
  "functions": [
    {"name": "isWet", "optional": {"answers": false, "documentation": "The registry paints the next round at once."}, "documentation": "Tells whether the paint is still wet.", "thread": "frame", "errors": [], "parameters": [], "returns": {"type": "bool", "documentation": "Whether the paint is wet."}}
  ]
}
```

A provider in C leaves the pointer of its table null, one in C++ does not override the function, and one in Lua has no method of that name. The client answers without a call, and the callbacks and the objects that the call hands over are released.

So a function that joins a service or an interface that plugins already give is always `optional`, and the plugins that do not know it go on. A provider of C++ or of Lua that [wraps a service](../core/plugins.md#wrapping-a-service) hands every function that it leaves out to the provider inside it, so a wrapper never hides a function that it does not know. The table of a wrapper in C says nothing of the provider inside, so it gives every function and calls the one inside itself.

The key `requiresOne` of an interface lists functions of which a provider gives at least one, and `together` functions of which it gives all or none. A registration, and a call that takes an object over, refuses a table that lacks a function that is not optional or that breaks one of the lists, with `invalid` and a sentence that names what is missing. A table of Lua is refused in the same way wherever a script hands it over: the entry of a registry, the service of a plugin, an argument and what a method returns. It may leave out the `release` that ends an object, since Lua lets go of its values by itself. A method that leaves the table later fails its call with `unsupported`. In C++, the compiler asks for every function that is not optional, and no check of the lists runs, since the base class fills the whole table. An object that a call returns is checked for its required functions as it arrives. One that lacks any fails the call with `failed` and goes back through its `release`, on the thread of the call, unless it is `borrowed`.

The functions of a large interface may belong to capabilities, such as those of a physics engine, which not every backend has. The key `capabilities` of the interface names a struct of the context whose boolean fields are the capabilities, each with the key `lacks`, the end of the sentence that says what a backend without it lacks. The key `capability` of a function names its field, or a list of fields of which each one brings the function. The backend returns the struct from a function, such as `getCapabilities`:

```json
{
  "structs": [
    {
      "name": "PaintCapabilities",
      "documentation": "What a brush offers besides strokes.",
      "fields": [{"name": "stencils", "type": "bool", "lacks": "cuts no stencils", "documentation": "The shapes that keep the paint out."}]
    }
  ],
  "interfaces": [
    {
      "name": "Brush",
      "documentation": "Paints strokes.",
      "capabilities": "PaintCapabilities",
      "functions": [
        {"name": "setStencil", "capability": "stencils", "documentation": "Keeps the paint out of a shape.", "thread": "frame", "errors": ["unsupported"], "parameters": [{"name": "shape", "type": "string", "documentation": "The name of the shape."}]}
      ]
    }
  ]
}
```

A provider gives such a function exactly when its backend names the capability. The client has `findMismatch`, which takes the struct and returns the first function that is missing or that belongs to a capability without a name, and the engine calls it once as the object arrives and refuses the object with a sentence that names both. A call of a function that is left out fails with `unsupported` and the sentence, or answers that there is nothing when it has no error, such as a list of joints. The provider of C++ takes `this` in its constructor, so its table leaves out what the class does not override.

An object that the receiver of a call takes over carries the key `taken` with `true` on its parameter, or on its field of the struct that the call takes, and the reference writes `taken` before its type. The receiver releases such an object exactly once, whenever it no longer needs it and also when the call fails, so the caller never uses or releases it again. Only an object whose interface has the function `release` takes the key. Every other object stays with the caller, which a receiver that keeps one asks to stay valid in the documentation, such as the scene of `isPreloaded`, which the question leaves where it was.

```json
{"name": "scene", "type": "object<Scene>", "taken": true, "documentation": "The scene."}
```

An object with the function `release` that a call returns belongs to the caller, which releases it once. An object that stays with its provider instead, such as the shared peer that `find` of `haylen.net.Peers` returns, carries the key `borrowed` with `true` on the `returns` of its function. The reference writes `borrowed` before its type, and its caller never releases it:

```json
"returns": {"type": "object<Peer>", "borrowed": true, "documentation": "The peer, which the caller never releases and which stays valid while it is shared."}
```

Every struct starts with a `HaylenStruct` header with its type, its flags and `next`, a chain of extension structs, in which a call carries what the struct itself does not hold.

A struct grows by a new field at its end. The source of a plugin that does not know the field compiles as before and leaves it at zero, so the zero of a new field always means what the struct meant without it. Such a field says so in the key `zero`, a sentence that the reference shows after its documentation, and the generator refuses a field that joined its struct later and has none. The file `contract.json` records how many fields each struct had when it joined the contract, and that is how the generator tells.

```json
{"name": "pitch", "type": "f32", "zero": "With 0, the sound keeps its own pitch.", "documentation": "The pitch, 1 for the one of the sound."}
```

The type of a struct is the FNV-1a hash of its qualified name, such as `haylen.core.Memory.Usage`, in the constant `HAYLEN_CORE_MEMORY_USAGE_TYPE`, which the struct of the client holds as `kType` with the name in `kTypeName`.

No side reads a struct of another type, in every build. The generated provider refuses a call that passes one with `invalid` and a sentence that names the struct, before the provider runs. The arguments of a callback and the items of a sink arrive by a pointer that tells nothing of the struct behind it, so the C++ layer reads them with `core::ContractStruct::read`, which throws a `ContractError` with `HAYLEN_RESULT_INVALID` for another struct: a callback of `ContractCallback::make` checks its arguments with it, and a sink reads each item with it. The header holds no size, since a plugin runs only on the version of the contract that built it, so both sides hold the same struct.

A struct that nobody filled means the same in C and in C++. The structs of the clients start with the zeros that a struct of C starts with, so a color is transparent, even though `math::Color{}` is white, and a plugin of C++ sets the color of what it draws as one of C does. A quaternion of only zeros is no rotation, so it stands for no turn.

A provider reads the structs it knows in a chain with `core::ContractChain::find` and lists their types in `getKnownChains`. The generated provider skips a chained struct that it does not know, unless the struct is marked `HAYLEN_STRUCT_REQUIRED`, and then the call fails with `unsupported` and names the struct, so a plugin built for a later version learns that a feature it needs is missing.

```cpp
class Log final : public haylen::core::LogProvider {
  public:
    std::span<const std::uint64_t> getKnownChains() const noexcept override {
        return kChains;
    }

    void write(const haylen::core::LogClient::Record& record) override {
        const HaylenCoreLogContext* context = haylen::core::ContractChain::find<HaylenCoreLogContext>(record.next, HAYLEN_CORE_LOG_CONTEXT_TYPE);
        // A context, when a plugin chained one, names the plugin that writes the line.
    }

    void addSink(HaylenCallback sink, const haylen::core::LogClient::SinkOptions& options) override;

  private:
    static constexpr std::array<std::uint64_t, 1> kChains{HAYLEN_CORE_LOG_CONTEXT_TYPE};
};
```

A callback that crosses the contract belongs to whoever receives it. A call that ends before its provider runs, such as a call of a service that no plugin provides, one without an object that it needs, one with a required struct that the provider does not know or one that a check of the contract refuses, releases every callback and every `taken` object that it hands over, through the `core::ContractArguments::Handover` that the generated client and the guard of the provider make first, so neither the caller nor the provider releases them. The receiver holds a callback in a `core::ContractCallback`, which releases it exactly once, and `ContractCallback::make` turns a C++ function into a callback. An answer that arrives in a callback and may have failed holds a `code` and a `message`, the same two texts that a call which fails at once writes into its error, and both are empty when the work ended well. A callback that fails returns its result with its sentence, as every function of the contract does, and `ContractCallback::invoke` throws the failure on the side of the code that invoked it: the exception itself when both sides live in one binary, and a `ContractError` with the sentence when the callback belongs to a plugin that ships as a library. A callback that a class writes by hand runs its body through `ContractCallback::run`.

## The rules of the entries

The command `haylen engine contract` refuses a description that breaks a rule, with a sentence that names the file and the entry:

- A function that creates or configures something, whose name starts with `create` or `configure`, takes its options in a last parameter `options` of a struct type, so options grow without a new function.
- A boolean parameter is only the one parameter of a function. Anything else is an enum or a field of an options struct.
- Every enum names its values, each name once, and a context names each of its stages once.
- Every function names its thread and its errors, an empty list when it cannot fail.
- Every type parses as a kind and names an entry that exists.
- No two contexts take the entries of each other, since the C header of a context includes the headers of the contexts whose entries it takes.
- No field and no parameter takes a name that the C form of a struct or a function keeps for itself: `header`, `next`, `self`, `error` and `result`, and no parameter of a function that can fail is named `failure` or `code`.
- No function is named `getObject`, `getClient`, `getInner`, `getInnerObject`, `isPresent`, `findMissing`, `findMismatch` or `getKnownChains`, which the clients and the providers of the C++ layer have themselves.
- A field that may hold nothing follows a `bool` field that tells whether it holds something, such as `fence` after `hasFence`. No value such as -1 stands for nothing, so a struct whose bytes are all 0 never names a thing that the caller did not mean, such as the file descriptor 0.
- A function returns no list, sink or callback, which it takes as a parameter instead.
- A function without errors carries no variant, whose conversion fails for a value that a language cannot hold.
- A function that takes a struct names the error `unsupported`, which a struct that the provider does not know and that is marked required fails it with.
- A registration says with the key `registration` what it belongs to, `object` only where its first parameter names an object and `service` only where it names none, and names the errors `invalid` and `stale`.
- A function of an interface or of a service may be `optional`, and `release` never is. Its answer is a value of its type, one that returns something says what an app sees then, one with `fails` names the error `unsupported`, and one that returns a variant takes only `fails`. The lists `requiresOne` and `together` name optional functions alone.
- A capability of a function is a field of the struct that `capabilities` of its interface names, whose type is `bool` and which gives `lacks`.
- A function that joined a service or an interface after it joined the contract is `optional`, and a function that every provider gave never leaves.
- A field that joined its struct after the struct joined the contract says in `zero` what its zero means, which is what the struct means without the field.
- A service with `absent` names the error `unsupported` in every function that can fail, which its client throws where no plugin provides the service.
- Every documentation, and the sentences of `absent`, `zero` and `fails`, is a sentence that starts with a capital letter or a backtick and ends with a period.
- Every field of an event takes a kind that a property of the type registry holds: `bool`, `i32`, `u32`, `i64`, `u64`, `f32`, `f64`, `string`, `vec2`, `vec3`, `vec4`, `dvec3`, `quat` or `color`.
- No two events of the description share a name, which names one type of the type registry, and no two contexts name one Lua module.

## The generated layers

The C header of a context declares a table for each service and interface. A function that can fail returns a `HaylenResult`, writes its value into `result` and its sentence into `error`, and a function that cannot fail returns its value directly.

```c
typedef struct HaylenCoreMemoryTable {
    void (*track)(void* self, HaylenName category, int64_t bytes);
    HaylenResult (*getUsage)(void* self, HaylenName category, HaylenCoreMemoryUsage* result, HaylenError* error);
} HaylenCoreMemoryTable;
```

The client of the C++ layer calls a table with C++ types and throws a `core::ContractError` with the result, the sentence and the detailed code of a call that failed. A call that succeeds allocates nothing.

```cpp
const haylen::core::MemoryClient memory(object);
try {
    const haylen::core::MemoryClient::Usage usage = memory.getUsage(category);
} catch (const haylen::core::ContractError& error) {
    // The error holds the result, such as "HAYLEN_RESULT_NOT_FOUND", and the sentence of the provider.
}
```

The provider of the C++ layer is a base class whose virtual functions a plugin implements. Its table runs every function through `core::ContractGuard`, so no C++ exception crosses the boundary: a `core::ContractError` keeps its result and code, any other exception becomes `failed` with its sentence, and a function without errors is `noexcept`. A provider returns a variant as a reference to a value that it keeps until its next call, so the text of the value stays valid while the caller reads it. The static `findProvider` returns the provider of C++ behind an object whose table is the table of its class, or null for an object that another implementation made, so a service takes its own objects back without a call through their table, such as the mixer that plays a sound of the engine from its memory and a sound of a plugin through its stream.

```cpp
class Memory final : public haylen::core::MemoryProvider {
  public:
    void track(HaylenName category, std::int64_t bytes) noexcept override;
    haylen::core::MemoryClient::Usage getUsage(HaylenName category) override;
    void listUsages(HaylenSink usages) noexcept override;
};
```

The Lua layer gets a provider of each service and interface whose functions all run on the frame thread and whose key `lua` gives no `reason` and no `called`, so nothing that the key keeps out of Lua, such as the content keys, reaches the Lua layer, `lua::<context>::Scripted<Name>Provider` in `engine/lua/include/haylen/lua/<context>/`, such as `lua::storage::ScriptedPreferencesProvider`, named after the provider of the C++ layer that it derives from, so no hand-written class of the Lua layer takes its name. It derives from that provider and from `lua::ScriptedProvider` and calls the method of the same name of a Lua table, which the [plugin file](../platform/plugins.md#services-of-the-contract-in-lua) of a plugin gives. A function that returns nothing and whose last parameter is a callback completes the callback with what the method returns, a table or a promise of one, unless the method returns nothing and calls the callback itself. A promise that rejects completes the callback with the failed answer that the key `failure` of the struct describes. A struct without the key cannot say that its call failed, so the callback takes an empty answer and the failure reaches the error screen, as an error that the method raises does, while a failure with the code `cancelled` only ends the call. The wait for a promise ends with the provider. An object of an interface with the function `release`, such as the motion of a tween, lives until its caller releases it, also when the plugin that gave its table stops first. Its table goes with the plugin, so a release that comes later calls no method, and any other call fails with a sentence that says that the Lua part of the plugin is not running. The class `lua::ScriptedProviders` makes the provider of a service by its name, and tells for every other service the function and the thread that keep Lua from providing it, or the reason of its key `lua`.

```cpp
std::unique_ptr<haylen::lua::ScriptedProvider> provider = haylen::lua::ScriptedProviders::create("haylen.storage.Preferences");
```

The Lua layer gets a client too, `lua::<context>::<Name>ClientBinding`, for each service and interface that code outside the engine reaches and whose key `lua` gives no `reason`, whose methods call the client of the C++ layer with the functions that the frame thread may call. A `release` ends the client, so a later call of the object is an error instead of a call of what is gone. A call that takes an object over ends the client of that object right before it runs, once every argument read, so a mistake in the arguments leaves the object with the script, and a later use is an error that names the service and the function that took it. An object that a provider of the Lua layer returns and that its caller releases ends for the script in the same way, while an object that a call hands over to a provider stays with the table until the script releases it or hands it on. Scripts receive a client wherever the contract hands them an object, such as the provider that a plugin wraps. The class `lua::ContractClients` installs the metatable of every client as the Lua state starts and tells, for each registry whose `add` takes an owner and objects that a table gives, the parameters that a contribution of a plugin file names. The class `lua::ContractValues` moves every value kind between the Lua stack and the C++ layer, with the storage that keeps what a call borrows, such as its texts and the providers of the tables that a script hands over, and the loans that end the objects and sinks that the engine lends to a script for one call.

## Events

A service lists in `events` the events that its provider publishes, each a struct whose name is the name of its type in the type registry, so scripts hear it with a lowercase first letter. The C header writes the struct of the event and the constant of its name, and the client of the service nests the C++ face of the event with three members: `Accessors`, which reads its fields for the type registry, so the inspector, the listeners of every plugin and the scripts read them while nothing writes them, `addType`, which registers its type through `haylen.core.Types` and returns its id, and `emit`, which publishes it through `haylen.core.Events`.

```json
{
  "name": "Painters",
  "kind": "registry",
  "documentation": "The registry of painters.",
  "events": [
    {
      "name": "Painted",
      "documentation": "The painters painted.",
      "fields": [{"name": "strokes", "type": "i64", "documentation": "The strokes that every painter painted together."}]
    }
  ],
  "functions": []
}
```

```cpp
// In the start of the provider, which publishes the event after every round.
paintedType = haylen::test::PaintersClient::Painted::addType(haylen::core::TypesClient(typesObject));
static_cast<void>(haylen::test::PaintersClient::Painted::emit(haylen::core::EventsClient(eventsObject), paintedType, {.strokes = 12}, ""));
```

## Registries

A registry is a service whose many entries come from many plugins, each entry an object of an interface that a plugin implements, such as a painter, a backend or a kind of asset. Every provider of the C++ layer hands its object to a registry as a client through `getClient`, and the header-only `core::ContractRegistry` of `haylen/core/ContractRegistry.hpp` keeps the entries of a registry: `add` answers a handle and takes an owner, whose end removes the entry through `addEndAction` of `haylen.core.Lifetimes`, `remove` takes the handle back and the end action with it through `removeEndAction`, so an owner that lives long keeps nothing of the entries that left, `get` and `forEach` reach the entries, and a handle of an entry that left fails with `stale`. Every handle of a registry of the engine comes from `core::SlotMap` of `haylen/core/SlotMap.hpp`, which holds the place of the entry in the low half of the handle and the generation of that place in the high half, so a handle whose entry left finds nothing even once another entry takes its place.

```cpp
class Painters final : public haylen::core::Plugin, public haylen::test::PaintersProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override;

    HaylenHandle add(haylen::test::PainterClient painter, HaylenOwner owner) override {
        return registry->add(painter, owner);
    }

    void remove(HaylenHandle painter) override {
        registry->remove(painter);
    }

    haylen::test::PaintersClient::Record getRecord() override;
    std::uint32_t paintAll(std::uint32_t strokes, std::string_view label) override;

  private:
    // Made in the start of the plugin with the client of "haylen.core.Lifetimes" that the plugin requires.
    std::optional<haylen::core::ContractRegistry<haylen::test::PainterClient>> registry;
};

// A plugin adds its painter under an owner of its own, whose end removes it.
painters.add(brush.getClient(), owner);
```

A registry whose entries code finds by name, such as the transports, the matchmakers and the authenticators of the network, derives its provider from the header-only `core::NamedRegistry` of `haylen/core/NamedRegistry.hpp`. It takes the noun of an entry and an example name for its sentences, refuses a name that does not start with the id of a plugin and a dot and a name that an entry already holds, and finds an entry by name with `find`. Its `resolve` gives the entry with a `core::Lifetime` that ends when the entry leaves, by `remove` or by the end of its owner, so code that keeps an entry fails with a sentence once the entry is gone instead of calling an object that left.

```cpp
haylen::core::NamedRegistry<haylen::net::TransportsProvider, haylen::net::TransportClient> transports{"transport", "store-network.Relay", haylen::net::TransportsClient::kName};

const auto relay = transports.resolve("store-network.Relay");
if (relay.lifetime.isEnded()) {
    // The transport left the registry after it was found.
}
```

## A service of C++

A plugin of C++ that links the engine writes a service with the same tools as the plugins of the engine. It derives the provider that the generator wrote for the service. These classes do the work that every service repeats:

| Class | What it does for a service |
| --- | --- |
| `core::Owners` | Turns the owner that a call names into the `core::Lifetime` that registrations of C++ take, and makes an owner that ends with a lifetime. |
| `core::OwnedEntries` | Keeps entries under handles. An entry leaves when its owner ends or when `remove` takes it out, and it leaves through one action. |
| `core::HeldCallback` | Keeps a callback of a plugin and releases it once, when its owner ends or when its holder goes. |
| `core::StateParts` | Makes the parts of the snapshots for objects that save their state through `core::StatePart`. |
| `core::ContractEnums` | Checks the enums of a call, which a plugin of C may fill with any number, and turns them into the enums of the engine by their names. |
| `core::ContractFailure` | Turns a `core::Result` into the code and the sentence of an answer, and an answer into a `core::Failure`. |
| `animation3d::SkeletonValues3D` | Converts the transforms and the bones of skeletons between C++ and the structs of the contract. |
| `core::ContractViews` | Reads the memory of a data view as floats, whole numbers or bytes. |
| `nodes::NodeKeys`, `nodes2d::NodeKeys2D` and `nodes3d::NodeKeys3D` | Find the nodes and the trees that a call names by their keys. |

A service reads the owner of a call first. An owner that ended throws there, before the call changed anything:

```cpp
HaylenHandle add(std::string_view name, haylen::debug::MonitorClient monitor, HaylenOwner owner) override {
    const haylen::core::Lifetime lifetime = owners->toLifetime(owner);
    return monitors.add({.name = std::string(name), .monitor = monitor}, lifetime);
}
```

The guide [a service of a C++ plugin](../core/extending.md#a-service-of-a-c-plugin) shows the whole plugin. A plugin that ships as a library links no engine, so it keeps its entries in a `core::ContractRegistry`, which is complete in its header and speaks to `haylen.core.Lifetimes` through the contract alone.

## Parameters of plugins

A plugin reads the values of its parameters through the contract, never through the package, since the kernel starts the plugins of the process before any package opens. The tooling writes the values of each engine part into its entry of `core::AppPlugins`, the JSON object `parameters` of the `HaylenAppPlugins.cpp` that every backend generates, or of the list that `--plugins` names for the desktop player and `haylen-headless`, with the defaults of `plugin.json` applied and the secret parameters whose `engine` is `true` taken from the environment of the build. The kernel answers them through `get` of `haylen.core.PluginParameters` on any thread, as a map that stays valid while the process runs, and a C++ test reads them through the fake `test::FakeCorePluginParameters`, as [the parameters of an engine part](../platform/plugins.md#the-parameters-of-an-engine-part) show with an example.

```cpp
const haylen::core::Variant values = haylen::core::PluginParametersClient(parameters).get("my-plugin");
const haylen::core::Variant* region = values.find("region");
```

## The fakes of the test kit

The command `haylen engine contract` also writes a fake of every service and interface into the test kit `haylen::test`, `test::Fake<Context><Name>` in `engine/test/include/haylen/test/`, such as `test::FakeCoreLog` and `test::FakeCoreAppConfig`, which the SDK installs with the other headers. A fake derives the provider of the C++ layer, records the name of every call in `calls`, in the order of the calls, and answers each call through the function of `answers` of the same name, which receives the arguments of the call. A call that the test sets no answer for returns the empty value of its type and releases the callbacks that it received, and an answer that throws reaches the caller as the failure of the call, as the table of every provider does. A function that cannot fail has no failure to give, which its fake marks `noexcept`, so an answer that throws there ends the test program. A test hands the object or the client of a fake to the code that it checks, such as a plugin that requires the service, and reads what reached it. A fake holds no lock, so the code under test calls it from one thread at a time.

```cpp
#include "haylen/test/FakeCoreLog.hpp"

haylen::test::FakeCoreLog log;
std::vector<std::string> messages;
log.answers.write = [&messages](const haylen::core::LogClient::Record& record) { messages.emplace_back(record.message); };
const HaylenObject object = log.getObject();
// The plugin under test writes through the object, and the test reads "log.calls" and "messages".
```

A project links the CMake target `haylen::test`, which links `haylen::engine`, and the fakes of the contexts of the Lua layer, such as `test::FakeLuaModules`, need `haylen::lua` as well. The harness `test::PluginHarness` of the kit hands the objects of fakes to a plugin through its definition and runs it as an engine does, which [the tests of a plugin](testing.md#the-tests-of-a-plugin) use.

## The description of the tests

The folder `engine/tests/data/contract/description` holds a description of the tests of the engine, the context `test` with the registry `haylen.test.Painters`, its interface `Painter` and its event `Painted`, which proves the events and the registries that the generator writes. The command `haylen engine contract` writes its layers into `engine/tests/data/contract/include`, which only the engine tests include, and grows its own version in its `contract.json`, while it writes neither the version header nor the reference page of the contract.

## The version and the checks

The file `engine/contract/contract.json` holds the version of the contract, the number of fields that each struct had and the functions that each service and interface needed when it joined it, and the digest of the contract, the SHA-256 of every file of the description and of the hand-written headers that every engine part compiles in: `HaylenContract.h`, the headers `haylen/core/Contract*.hpp` and what they include, such as `Variant.hpp` and the vectors of `haylen/math/`. It also covers the C headers and the clients and providers that the generator writes, so a generator that writes other code grows the version too, while one that writes the same code does not. A prebuilt part carries their inline code and their layouts, so it runs only on an engine that holds the same ones. The command `haylen engine contract` grows the version when the digest changed, writes the generated files, formats them with `clang-format` and removes the generated files that no entry names anymore.

```sh
haylen engine contract
haylen engine contract --check
```

With `--check` it writes nothing and fails on a broken rule, on a description or a header that changed without a new version and on a generated file that differs from what the description generates or that no entry names, and the `checks` job of the code checks of continuous integration runs it. Every generated C and C++ file starts with a line that names its description and the digest of the rest of the file, so a file edited by hand shows.
