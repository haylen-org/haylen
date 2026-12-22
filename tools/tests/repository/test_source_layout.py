import re
from pathlib import PurePosixPath

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources
from tests.support.namespace_scope import NamespaceScope
from tests.support.tracked_files import TrackedFiles


class SourceLayoutTest:
    """The sources sit where a reader looks for them and reach only what their layer allows: a source of `engine/src` sits next to its header or in a folder of one implementation under it, every file of the platform lives in the namespace of its folder, the source of a header of the Lua toolkit sits in `toolkit/` or in the folder of its header, the engine names no folder of the samples or the templates, apps include only the public headers of the engine, and a macro only configures a dependency."""

    # The folders that hold one implementation of a capability among others, of which the build picks one by the system interface, by what the platform allows or by whether Varn builds its TLS.
    VARIANTS = frozenset({"android", "libffi", "linux", "poco", "posix", "quic", "unavailable", "web", "windows"})
    # The folders of the runtime of one platform, whose files live in the namespace `haylen::platform::<folder>`, while the root of the runtime, its folder `native` and the files of the context of the platform live in `haylen::platform`.
    PLATFORM_FOLDERS = frozenset({"android", "apple", "cldr", "headless", "linux", "openxr", "posix", "sdl", "server", "web", "windows", "worker"})
    PLATFORM_ROOTS = ("engine/include/haylen/platform/", "engine/src/platform/", "engine/src/runtime/", "engine/tests/platform/", "engine/tests/runtime/")
    NAMESPACE = re.compile(r"\bnamespace\s+([\w:]+)\s*\{")
    FORWARD_DECLARATION = re.compile(r"\b(?:class|struct)\s+\w+\s*;")
    SPECIALIZATION = re.compile(r"\btemplate\s*<\s*>\s*(?:class|struct)\s+[\w:]+\s*<[^{;]*?>[^{;]*\{")
    OWN_HEADER = re.compile(r'#\s*(?:include|import)\s*"haylen/([^"]+\.(?:hpp|h))"')
    FIRST_HEADER = re.compile(r'#\s*(?:include|import)\s*"([^"]+\.(?:hpp|h))"')
    APP_SUFFIXES = (".c", ".cpp", ".h", ".hpp", ".m", ".mm")
    QUOTED_INCLUDE = re.compile(r'^\s*#\s*(?:include|import)\s*"([^"]+)"', re.MULTILINE)
    DEFINE = re.compile(r"^\s*#\s*define\s+([^\s(]+)", re.MULTILINE)
    # The macros that configure a dependency before its header or its implementation, the system headers of Windows among them, and the macro that exports the functions of a native library.
    DEPENDENCY_MACROS = re.compile(r"^(?:STB\w*|STBI_\w+|MINIAUDIO_\w+|ENABLE_VHACD_\w+|VMA_\w+|NANOSVG\w*|SDL_\w+|WIN32_LEAN_AND_MEAN|NOMINMAX|[A-Z0-9_]+_EXPORT|\{\{MACRO\}\}_EXPORT)$")

    @staticmethod
    def own_header(name: str, text: str) -> str | None:
        """The header that a source implements, the header of its own name that it includes first, such as `runtime/web/Battery.hpp` for `runtime/web/Battery.cpp`, which then only uses the public header `haylen/platform/Battery.hpp` of the same name, or nothing for a header and a source without one."""
        first = SourceLayoutTest.FIRST_HEADER.search(text)
        if name.endswith((".h", ".hpp")) or not first or PurePosixPath(first.group(1)).stem != PurePosixPath(name).stem:
            return None
        return first.group(1)

    @staticmethod
    def header_folder(include: str) -> PurePosixPath:
        """The folder of `engine/src` that mirrors the folder of a header that a source includes, a public one such as `haylen/platform/Battery.hpp` or a private one such as `runtime/web/Battery.hpp`."""
        header = PurePosixPath(include)
        if header.parts[0] == "haylen":
            return header.relative_to("haylen").parent
        return header.parent

    @staticmethod
    def misplaced_source(name: str, text: str) -> str | None:
        """The header that a source of `engine/src` implements when the source lies neither in the folder of the header nor in a folder of one implementation right under it, or nothing."""
        own = SourceLayoutTest.own_header(name, text)
        if not own:
            return None
        header = SourceLayoutTest.header_folder(own)
        folder = PurePosixPath(name).relative_to("engine/src").parent
        if folder == header or (folder.parent == header and folder.name in SourceLayoutTest.VARIANTS):
            return None
        return own

    @staticmethod
    def platform_namespace(name: str, text: str) -> str:
        """The namespace of a file of the platform: `haylen::platform::<folder>` in a folder of the runtime of one platform, such as `haylen::platform::sdl::linux` in `runtime/sdl/linux/`, and `haylen::platform` elsewhere. A source in a folder of one implementation takes the namespace of the folder of the header it implements."""
        own = SourceLayoutTest.own_header(name, text)
        relative = PurePosixPath(name.removeprefix("engine/include/haylen/").removeprefix("engine/src/").removeprefix("engine/tests/"))
        folder = SourceLayoutTest.header_folder(own) if own else relative.parent
        platform = folder.parts[1:] if folder.parts[:1] == ("runtime",) else ()
        if not platform or platform[0] not in SourceLayoutTest.PLATFORM_FOLDERS:
            return "haylen::platform"
        return "::".join(("haylen", "platform", *platform))

    @staticmethod
    def declares_only_others(body: str) -> bool:
        """Whether the block of a namespace holds only forward declarations and the specializations of the templates of its context, such as the `core::EnumNames` of an enum of the platform."""
        rest = SourceLayoutTest.FORWARD_DECLARATION.sub("", body)
        specialization = SourceLayoutTest.SPECIALIZATION.search(rest)
        while specialization:
            end = NamespaceScope.matching_brace(rest, specialization.end() - 1)
            rest = rest[: specialization.start()] + rest[end + 1 :].lstrip().removeprefix(";")
            specialization = SourceLayoutTest.SPECIALIZATION.search(rest)
        return not rest.strip()

    @staticmethod
    def foreign_namespaces(name: str, text: str) -> list[str]:
        """The namespaces of a file of the platform, other than the namespace of its folder, that declare more than forward declarations and specializations of templates."""
        expected = SourceLayoutTest.platform_namespace(name, text)
        code = NamespaceScope.stripped(text)
        foreign = []
        for block in SourceLayoutTest.NAMESPACE.finditer(code):
            start = block.end() - 1
            body = code[start + 1 : NamespaceScope.matching_brace(code, start)]
            if block.group(1) != expected and not SourceLayoutTest.declares_only_others(body):
                foreign.append(block.group(1))
        return foreign

    @staticmethod
    def misplaced_toolkit_source(name: str, text: str) -> str | None:
        """The header of the toolkit of `engine/lua/include/haylen/lua/` that a source of `engine/lua/src` implements when the source lies outside its folder, or nothing. The sources of the headers at the top of the toolkit sit in `toolkit/`, and those of a folder of the toolkit, such as `2d/` or `modules/`, under the folder of that name."""
        own = SourceLayoutTest.OWN_HEADER.search(text)
        source = PurePosixPath(name).relative_to("engine/lua/src")
        if not own or not own.group(1).startswith("lua/") or PurePosixPath(own.group(1)).stem != source.stem:
            return None
        header = PurePosixPath(own.group(1)).relative_to("lua").parent
        folder = PurePosixPath("toolkit") if header == PurePosixPath(".") else PurePosixPath(header.parts[0])
        if source.parts[: len(folder.parts)] == folder.parts:
            return None
        return f"haylen/{own.group(1)}"

    @staticmethod
    def repository_folders() -> re.Pattern[str]:
        """The paths of the folders of the samples and the templates, such as `samples/tests/` or `templates/lua/`, which name the content of the repository rather than a folder of an app."""
        folders = sorted({"/".join(PurePosixPath(name).parts[:2]) for name in TrackedFiles.names("samples", "templates")})
        return re.compile(r"\b(?:" + "|".join(re.escape(folder) for folder in folders) + r")\b")

    @staticmethod
    def private_include(included: str) -> bool:
        """Whether a quoted include of an app reaches a header of the engine that is not public, where the test kit that the tests of plugins include is public too."""
        if included.startswith("haylen/"):
            return not any((root / included).is_file() for root in (Repository.ENGINE / "include", Repository.ENGINE / "lua" / "include", Repository.ENGINE / "test" / "include"))
        return any((root / included).is_file() for root in (Repository.ENGINE / "src", Repository.ENGINE / "lua" / "src"))

    def test_a_source_sits_next_to_its_header_or_in_a_folder_of_one_implementation_under_it(self):
        misplaced = []
        for name, text in EngineSources.read().items():
            if name.startswith("engine/src/") and not name.endswith((".h", ".hpp")):
                header = SourceLayoutTest.misplaced_source(name, text)
                if header:
                    misplaced.append(f"{name} implements {header}")
        assert misplaced == []

    def test_the_source_of_a_header_of_the_lua_toolkit_sits_in_its_folder(self):
        misplaced = []
        for name, text in EngineSources.read().items():
            if name.startswith("engine/lua/src/") and not name.endswith((".h", ".hpp")):
                header = SourceLayoutTest.misplaced_toolkit_source(name, text)
                if header:
                    misplaced.append(f"{name} implements {header}")
        assert misplaced == []

    def test_the_scan_finds_a_source_of_the_lua_toolkit_outside_its_folder(self):
        assert SourceLayoutTest.misplaced_toolkit_source("engine/lua/src/runtime/Promise.cpp", '#include "haylen/lua/Promise.hpp"') == "haylen/lua/Promise.hpp"
        assert SourceLayoutTest.misplaced_toolkit_source("engine/lua/src/toolkit/Promise.cpp", '#include "haylen/lua/Promise.hpp"') is None
        assert SourceLayoutTest.misplaced_toolkit_source("engine/lua/src/2d/graphics/TypeConverter2D.cpp", '#include "haylen/lua/2d/TypeConverter2D.hpp"') is None
        assert SourceLayoutTest.misplaced_toolkit_source("engine/lua/src/toolkit/AssetsModule.cpp", '#include "haylen/lua/modules/AssetsModule.hpp"') == "haylen/lua/modules/AssetsModule.hpp"
        assert SourceLayoutTest.misplaced_toolkit_source("engine/lua/src/runtime/Autoloads.cpp", '#include "runtime/Autoloads.hpp"') is None

    def test_every_file_of_the_platform_lives_in_the_namespace_of_its_folder(self):
        foreign = []
        for name, text in EngineSources.read().items():
            if name.startswith(SourceLayoutTest.PLATFORM_ROOTS):
                foreign += [f"{name}: {space}" for space in SourceLayoutTest.foreign_namespaces(name, text)]
        assert foreign == []

    def test_the_scan_finds_a_file_of_the_platform_outside_the_namespace_of_its_folder(self):
        assert SourceLayoutTest.foreign_namespaces(
            "engine/src/runtime/web/AudioOutput.cpp", '#include "runtime/web/AudioOutput.hpp"\nnamespace haylen::audio {\nvoid AudioOutput::start() {}\n}\n'
        ) == ["haylen::audio"]
        assert SourceLayoutTest.foreign_namespaces("engine/src/runtime/web/Audio.hpp", "namespace haylen::core {\nclass Engine;\n}\nnamespace haylen::platform::web {\nclass Audio {};\n}\n") == []
        assert (
            SourceLayoutTest.foreign_namespaces(
                "engine/src/runtime/android/Thermal.hpp",
                "namespace haylen::platform::android {\nenum class Thermal { Cool };\n}\nnamespace haylen::core {\ntemplate <>\nstruct EnumNames<platform::android::Thermal> : EnumTable<platform::android::Thermal> {\nstatic constexpr auto kNames = 1;\n};\n}\n",
            )
            == []
        )
        assert SourceLayoutTest.foreign_namespaces("engine/src/runtime/sdl/linux/Paces.hpp", "namespace haylen::platform::sdl::linux {\nclass Paces {};\n}\n") == []
        assert (
            SourceLayoutTest.foreign_namespaces(
                "engine/src/runtime/posix/CrashHandlers.cpp", '#include "runtime/CrashHandlers.hpp"\nnamespace haylen::platform {\nvoid CrashHandlers::install() {}\n}\n'
            )
            == []
        )
        assert SourceLayoutTest.foreign_namespaces("engine/tests/runtime/linux/ReaderTests.cpp", "namespace haylen::platform {\nclass ReaderTest {};\n}\n") == ["haylen::platform"]
        assert SourceLayoutTest.foreign_namespaces("engine/src/runtime/apple/HaylenView.mm", "@implementation HaylenView\n@end\n") == []

    def test_the_scan_finds_a_source_outside_the_folder_of_its_header(self):
        assert SourceLayoutTest.misplaced_source("engine/src/platform/web/LibraryLoader.cpp", '#include "platform/native/LibraryLoader.hpp"') == "platform/native/LibraryLoader.hpp"
        assert SourceLayoutTest.misplaced_source("engine/src/net/poco/WebSocketListener.cpp", '#include "net/WebSocketListener.hpp"') is None
        assert SourceLayoutTest.misplaced_source("engine/src/platform/native/NativeLibraries.cpp", '#include "haylen/platform/NativeLibraries.hpp"') == "haylen/platform/NativeLibraries.hpp"
        assert SourceLayoutTest.misplaced_source("engine/src/ui/components/collections/CollectionIds.cpp", '#include "haylen/ui/CollectionIds.hpp"') == "haylen/ui/CollectionIds.hpp"
        assert SourceLayoutTest.misplaced_source("engine/src/platform/native/libffi/NativeCallback.cpp", '#include "haylen/platform/native/NativeCallback.hpp"') is None
        assert SourceLayoutTest.misplaced_source("engine/src/ui/Gui.cpp", '#include "haylen/ui/Gui.hpp"') is None
        assert SourceLayoutTest.misplaced_source("engine/src/ui/Backend.cpp", '#include "haylen/ui/Context.hpp"') is None
        assert SourceLayoutTest.misplaced_source("engine/src/runtime/web/Battery.cpp", '#include "runtime/web/Battery.hpp"\n#include "haylen/platform/Battery.hpp"') is None

    def test_the_engine_names_no_folder_of_the_samples_or_the_templates(self):
        folders = SourceLayoutTest.repository_folders()
        assert folders.search("Run `samples/tests` on the headless player.")
        naming = []
        for name in TrackedFiles.names("engine"):
            content = (Repository.ROOT / name).read_bytes()
            if b"\0" in content:
                continue
            for number, line in enumerate(content.decode("utf-8").splitlines(), 1):
                found = folders.search(line)
                if found:
                    naming.append(f"{name}:{number}: {found.group(0)}")
        assert naming == []

    def test_apps_include_only_the_public_headers_of_the_engine(self):
        assert SourceLayoutTest.private_include("core/EngineState.hpp")
        assert SourceLayoutTest.private_include("haylen/core/EngineState.hpp")
        assert not SourceLayoutTest.private_include("haylen/core/Engine.hpp")
        assert not SourceLayoutTest.private_include("haylen/test/PluginHarness.hpp")
        including = []
        for name in TrackedFiles.names("samples", "templates"):
            if name.endswith(SourceLayoutTest.APP_SUFFIXES):
                text = (Repository.ROOT / name).read_text(encoding="utf-8")
                including += [f"{name}: {included}" for included in SourceLayoutTest.QUOTED_INCLUDE.findall(text) if SourceLayoutTest.private_include(included)]
        assert including == []

    def test_macros_only_configure_dependencies(self):
        defining = []
        for name in TrackedFiles.names("engine", "samples", "templates"):
            if name.endswith((*SourceLayoutTest.APP_SUFFIXES, ".in")):
                text = (Repository.ROOT / name).read_text(encoding="utf-8")
                defining += [f"{name}: {macro}" for macro in SourceLayoutTest.DEFINE.findall(text) if not SourceLayoutTest.DEPENDENCY_MACROS.match(macro)]
        assert defining == []
