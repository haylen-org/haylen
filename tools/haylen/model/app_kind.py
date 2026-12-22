from enum import StrEnum


class AppKind(StrEnum):
    """The kind of an app, which decides only what its build compiles and loads: a Lua app runs its Lua modules in the player of the engine, and a C++ app compiles its own sources against the engine SDK. An app of the kind of a language runtime of a plugin, such as `csharp`, builds as a Lua app without the Lua layer, since the player of the engine asks the runtime of its kind for its application."""

    LUA = "lua"
    CPP = "cpp"
