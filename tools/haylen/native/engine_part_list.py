from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.engine_part import EnginePart


class EnginePartList:
    """Writes `HaylenAppPlugins.cpp`, which every app of every backend compiles once: the definition of `haylen::core::AppPlugins::getEntries` with the id and the entry of the plugin contract of every engine part that the app links, in load order, each declared with `HAYLEN_PLUGIN_EXPORT` as its definition is, which the engine adds to the plugin set after its built-in plugins, the definition of `haylen::core::AppPlugins::getBuiltIns` with the optional built-in plugins that the app keeps, and for an app that runs Lua the definition of `haylen::lua::AppModules::getEntries` with their Lua modules, so the link of the app takes the code of those plugins alone."""

    FILE = "HaylenAppPlugins.cpp"

    @staticmethod
    def source(parts: tuple[EnginePart, ...], built_ins: tuple[BuiltInPlugins.Plugin, ...], lua: bool) -> str:
        modules = tuple(module for plugin in built_ins for module in plugin.modules) if lua else ()
        includes = ["#include <array>", "#include <span>", "", "#include <haylen/core/AppPlugins.hpp>"]
        if lua:
            includes.append("#include <haylen/lua/AppModules.hpp>")
        includes += [f"#include <{plugin.header}>" for plugin in built_ins]
        includes += [f"#include <{module.header}>" for module in modules]
        lines = [
            "// The engine parts of the plugins of the app and the optional built-in plugins of the engine that it keeps, which the tooling writes from the plugins that apply to the target and the `engine` section of `haylen.json`.",
            *includes,
            "",
        ]
        lines += [f'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult {part.entry}(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' for part in parts]
        if parts:
            lines.append("")
        lines += EnginePartList.function(
            "std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries()", "Entry", "kEntries", [f'{{"{part.id}", &{part.entry}}}' for part in parts]
        )
        lines += EnginePartList.function(
            "std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns()",
            "BuiltIn",
            "kBuiltIns",
            [f'{{"{plugin.id}", &createBuiltIn<{plugin.cpp_class}>}}' for plugin in built_ins],
        )
        if lua:
            lines += EnginePartList.function(
                "std::span<const haylen::lua::AppModules::Entry> haylen::lua::AppModules::getEntries()",
                "Entry",
                "kEntries",
                [f'{{"{module.name}", &create<{module.cpp_class}>}}' for module in modules],
            )
        return "\n".join(lines)

    @staticmethod
    def function(signature: str, type_name: str, constant: str, entries: list[str]) -> list[str]:
        """The lines of a function that returns a constant array of entries, or an empty list without entries."""
        lines = [f"{signature} {{"]
        if entries:
            lines.append(f"    static constexpr std::array<{type_name}, {len(entries)}> {constant}{{{{{', '.join(entries)}}}}};")
            lines.append(f"    return {constant};")
        else:
            lines.append("    return {};")
        return [*lines, "}", ""]
