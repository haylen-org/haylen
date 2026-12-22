from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.engine_part import EnginePart


class EnginePartList:
    """Writes `HaylenAppPlugins.cpp`, which every app of every backend compiles once: the definition of `haylen::core::AppPlugins::getEntries` with the id and the entries of the plugin contract of every engine part that the app links, in load order, each declared with `HAYLEN_PLUGIN_EXPORT` as its definition is, whose plugin of the engine scope the engine adds to the plugin set of every engine after its built-in plugins, and whose plugin of the process scope, with the services that `haylen.json` chooses it for, the process adds to the plugins of the process after the plugin of the runtime, the definition of `haylen::core::AppPlugins::getBuiltIns` with the optional built-in plugins that the app keeps, for an app that runs Lua the definition of `haylen::lua::AppModules::getEntries` with their Lua modules, so the link of the app takes the code of those plugins alone, and for the app of a language runtime the application of its program, which links no Lua and plays only the apps that the runtime of its kind makes."""

    FILE = "HaylenAppPlugins.cpp"

    @staticmethod
    def source(parts: tuple[EnginePart, ...], built_ins: tuple[BuiltInPlugins.Plugin, ...], app: AppManifest) -> str:
        lua = app.runs_lua
        modules = tuple(module for plugin in built_ins for module in plugin.modules) if lua else ()
        kind = app.runtime
        runtime = kind is not None
        standard = ["array", "memory", "span", "stdexcept", "string_view"] if runtime else ["array", "span", "string_view"]
        engine = ["haylen/core/AppPlugins.hpp", "haylen/core/Application.hpp", "haylen/core/PluginSet.hpp"] if runtime else ["haylen/core/AppPlugins.hpp"]
        if lua:
            engine.append("haylen/lua/AppModules.hpp")
        includes = [*(f"#include <{header}>" for header in standard), "", *(f"#include <{header}>" for header in engine)]
        includes += [f"#include <{plugin.header}>" for plugin in built_ins]
        includes += [f"#include <{module.header}>" for module in modules]
        lines = [
            "// The engine parts of the plugins of the app and the optional built-in plugins of the engine that it keeps, which the tooling writes from the plugins that apply to the target and the `engine` section of `haylen.json`.",
            *includes,
            "",
        ]
        lines += [f'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult {entry}(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' for part in parts for entry in part.entries]
        if parts:
            lines.append("")
        lines += EnginePartList.function(
            "std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries()",
            "Entry",
            "kEntries",
            [entry for part in parts for entry in EnginePartList.entries(part)],
            EnginePartList.choices(parts),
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
        if kind is not None:
            lines += EnginePartList.application(kind)
        return "\n".join(lines)

    @staticmethod
    def application(kind: str) -> list[str]:
        """The application of the program of an app of a language runtime, which the player makes only for a Lua or a C++ app, such as one that the app launches, and which refuses it, since the program holds neither."""
        message = f'This app plays only the apps of the kind \\"{kind}\\" of its language runtime, so it plays no Lua or C++ app. Run those apps with \\"haylen app run\\".'
        return [
            "std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {",
            f'    throw std::invalid_argument("{message}");',
            "}",
            "",
            "void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}",
            "",
        ]

    @staticmethod
    def entries(part: EnginePart) -> list[str]:
        """The entries of one engine part, its plugin of the engine scope first, and its plugin of the process scope with that scope and its chosen services."""
        entries = [] if part.entry is None else [f'{{"{part.id}", &{part.entry}}}']
        if part.process_entry is not None:
            chooses = f", {EnginePartList.choices_name(part)}" if part.chooses else ""
            entries.append(f'{{"{part.id}", &{part.process_entry}, haylen::core::PluginDefinition::Scope::Process{chooses}}}')
        return entries

    @staticmethod
    def choices_name(part: EnginePart) -> str:
        """The constant with the services that `haylen.json` chooses the plugin of the process scope of a part for, such as `kStudioClipboardChooses`."""
        return "k" + "".join(word.capitalize() for word in part.id.split("-")) + "Chooses"

    @staticmethod
    def choices(parts: tuple[EnginePart, ...]) -> list[str]:
        """The lines of the constants with the chosen services of the plugins of the process scope, which their entries point to."""
        lines = []
        for part in parts:
            if part.process_entry is not None and part.chooses:
                services = ", ".join(f'"{service}"' for service in part.chooses)
                lines.append(f"    static constexpr std::array<std::string_view, {len(part.chooses)}> {EnginePartList.choices_name(part)}{{{services}}};")
        return lines

    @staticmethod
    def function(signature: str, type_name: str, constant: str, entries: list[str], constants: list[str] | None = None) -> list[str]:
        """The lines of a function that returns a constant array of entries after the constants that they point to, or an empty list without entries."""
        lines = [f"{signature} {{", *(constants or [])]
        if entries:
            lines.append(f"    static constexpr std::array<{type_name}, {len(entries)}> {constant}{{{{{', '.join(entries)}}}}};")
            lines.append(f"    return {constant};")
        else:
            lines.append("    return {};")
        return [*lines, "}", ""]
