from collections.abc import Mapping, Sequence


class LinkedLibraryList:
    """Writes `HaylenAppNativeLibraries.cpp`, which every app of every backend compiles once: the definition of `haylen::platform::AppNativeLibraries::add`, which the process calls as it starts, with every native library that the app links statically and the symbols of it that Lua reaches. These references keep the symbols in the app against dead code stripping, and Lua finds them by name without the app exporting them. An app that links no library statically adds none."""

    FILE = "HaylenAppNativeLibraries.cpp"

    @staticmethod
    def source(libraries: Mapping[str, Sequence[str]]) -> str:
        """The source for the libraries by their names, each with the C functions of it that Lua calls."""
        lines = [
            "// The native libraries that the app links statically, which the tooling writes from the native libraries of the app and its plugins.",
            "#include <haylen/platform/native/AppNativeLibraries.hpp>",
            "",
        ]
        lines += [f'extern "C" void {symbol}();' for symbols in libraries.values() for symbol in symbols]
        if libraries:
            lines.append("")
        lines += ["namespace haylen::platform {", ""]
        if libraries:
            lines.append("void AppNativeLibraries::add(NativeLibraries& libraries) {")
            for name, symbols in libraries.items():
                entries = ", ".join(f'{{"{symbol}", reinterpret_cast<void*>(&{symbol})}}' for symbol in symbols)
                lines.append(f'    libraries.addLinked("{name}", {{{entries}}});')
            lines.append("}")
        else:
            lines.append("void AppNativeLibraries::add(NativeLibraries&) {}")
        lines += ["", "}", ""]
        return "\n".join(lines)
