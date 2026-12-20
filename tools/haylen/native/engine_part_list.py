from haylen.model.engine_part import EnginePart


class EnginePartList:
    """Writes `HaylenAppPlugins.cpp`, which every app of every backend compiles once: the definition of `haylen::core::AppPlugins::getEntries` with the id and the entry of the plugin contract of every engine part that the app links, in load order, each declared with `HAYLEN_PLUGIN_EXPORT` as its definition is, which the engine adds to the plugin set after its built-in plugins."""

    FILE = "HaylenAppPlugins.cpp"

    @staticmethod
    def source(parts: tuple[EnginePart, ...]) -> str:
        includes = ["#include <array>", "#include <haylen/core/AppPlugins.hpp>"] if parts else ["#include <haylen/core/AppPlugins.hpp>"]
        lines = ["// The engine parts of the plugins of the app, which the tooling writes from the plugins that apply to the target.", *includes, ""]
        lines += [f'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult {part.entry}(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' for part in parts]
        if parts:
            lines.append("")
        lines += ["namespace haylen::core {", "", "std::span<const AppPlugins::Entry> AppPlugins::getEntries() {"]
        if parts:
            entries = ", ".join(f'{{"{part.id}", &{part.entry}}}' for part in parts)
            lines.append(f"    static constexpr std::array<Entry, {len(parts)}> kEntries{{{{{entries}}}}};")
            lines.append("    return kEntries;")
        else:
            lines.append("    return {};")
        lines += ["}", "", "}", ""]
        return "\n".join(lines)
