import re
from pathlib import PurePosixPath
from typing import ClassVar

import pytest

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources
from tests.support.tracked_files import TrackedFiles


class LayerIsolationTest:
    """The engine reaches SDL only through its platform layer and each graphics API only through its GPU device, so the Lua API never changes with the platform or the graphics API that draws, Recast and Detour stay behind the navigation of 3D and Manifold behind the booleans of meshes, and 2D, 3D and the GPU layers under them stay apart, in their shaders as in their code, so each dimension builds on the GPU layers alone and never on the other, while the folders without a dimension reach none but through the plugins and Lua modules that wire a dimension in and the UI that draws through 2D graphics, and the storage includes no other subsystem, whose settings reach it as sections of the settings store, while the library of the engine compiles no code of a platform and includes no header of the runtime of the platforms, which reaches the engine only through the setup of each engine and the services of the contract. Only the QUIC of the engine reaches the headers of ngtcp2, which the engine builds only where Varn builds its TLS."""

    ENGINE_SOURCES = re.compile(r"set\(HAYLEN_ENGINE_SOURCES\n(.*?)\n\)|list\(APPEND HAYLEN_ENGINE_SOURCES ([^)]*)\)", re.DOTALL)
    SYSTEM_APIS = ("posix", "windows", "web")
    QUOTED_INCLUDE = re.compile(r'^\s*#\s*(?:include|import)\s*"([^"]+)"', re.MULTILINE)
    # The folders whose code only the runtime of one platform compiles, while the folders `posix`, `windows` and `web` of a context hold the code of the system interface that the build picks.
    PLATFORM_FOLDERS = frozenset({"android", "apple", "headless", "linux", "sdl", "worker"})
    SHADER_INCLUDE = re.compile(r"^\s*@include\s+(\S+)", re.MULTILINE)

    # What a file never includes or names, each rule with the files that it covers, all of them for the ones that a library stays behind, and the pattern of what stays out.
    RULES: ClassVar[dict[str, tuple[str, str]]] = {
        "only the platform layer of SDL reaches SDL": (r"(?!engine/(?:src|tests)/runtime/sdl/)", r'#\s*(?:include|import)\s*[<"]SDL3/|\bSDL_\w+\s*\('),
        "only the GPU devices include the headers of their graphics APIs": (
            r"(?!engine/(?:src|tests)/gpu/)",
            r'#\s*(?:include|import)\s*[<"](?:Metal/|QuartzCore/CAMetalLayer|d3d1[12]|dxgi|vulkan/|volk\.h|GLES\d?/|GL/|webgpu/)',
        ),
        "the Lua bindings know no host": (
            r"engine/lua/(?:include|src)/",
            r'#\s*include\s*"(?:gpu/NullDevice|runtime/(?:ServiceWindow|NativeWindow|Player|Process|RuntimePlugin)|runtime/(?:sdl|worker|apple|android|web|windows|linux|posix|headless|native)/)',
        ),
        # The plugins of other contexts may wire a dimension into the engine, so the rule of the folders without a dimension leaves every plugin out.
        "the plugins of graphics depend on no dimension": (r"engine/(?:include/haylen|src)/graphics/(?:\w+/)*\w+Plugin\.(?:hpp|cpp)$", r'#\s*include\s*"(?:haylen/)?[23]d/'),
        # A renderer of a plugin sees only the public headers of graphics, so the built-in renderers take nothing more.
        "2D and 3D reach graphics through its public headers": (r"engine/(?:src|tests)/[23]d/", r'#\s*include\s*"graphics/'),
        # A plugin of another repository does what a built-in one does only while these plugins build on public headers, besides their own and the ones that both dimensions of their subject share.
        "physics reaches the rest of the engine through its public headers": (r"engine/src/(?:[23]d/)?physics/", r'#\s*include\s*"(?!haylen/|(?:[23]d/)?physics/)'),
        "navigation reaches the rest of the engine through its public headers": (r"engine/src/(?:[23]d/)?navigation/", r'#\s*include\s*"(?!haylen/|(?:[23]d/)?navigation/)'),
        # Every font of an app has one owner, so a name, a fallback, a shaper and a font of the system reach the text of every part alike.
        "only the text plugin and the font library make a font from the bytes of a font file": (
            r"engine/(?!(?:tests|bench|lua/tests|src/text/(?:TextPlugin|FontLibrary|TrueTypeFont|FontFile|OpenTypeFormat)\.cpp$|include/haylen/text/TrueTypeFont\.hpp$))",
            r"\bmake_(?:shared|unique)<(?:const\s+)?(?:\w+::)*TrueTypeFont>|\bnew\s+(?:\w+::)*TrueTypeFont\b|\bTrueTypeFont(?:\s+\w+)?\s*[({]|\bFontFile::(?:read|countFaces)\b|\bhb_(?:blob|face)_create",
        ),
        "only the booleans of 3D meshes reach Manifold": (r"(?!engine/src/3d/procedural/manifold/)", r'#\s*include\s*[<"]manifold/'),
        "only the private parts of 3D navigation reach Recast and Detour": (r"(?!engine/src/3d/navigation/)", r'#\s*include\s*[<"](?:Recast|Detour)\w*\.h[>"]'),
        "the public headers of XR include no framework of a platform": (
            r"engine/include/haylen/xr/",
            r'#\s*(?:include|import)\s*[<"](?:SwiftUI/|ARKit/|RealityKit/|CompositorServices/|jni\.h|openxr/)',
        ),
    }
    # The libraries that one private folder of `engine/src` keeps for itself and its tests, each with the pattern of its headers and types. The headers of Jolt hold inline SIMD code, Box2D is one backend of 2D physics among others, and the engine builds ngtcp2 only where Varn builds its TLS.
    KEPT_LIBRARIES: ClassVar[dict[str, tuple[str, str]]] = {
        "Jolt": ("3d/physics/jolt", r"#\s*include\s*<Jolt/"),
        "Box2D": ("2d/physics/box2d", r"#\s*include\s*<box2d/|\bb2[A-Z]\w*"),
        "ngtcp2": ("net/quic", r"#\s*include\s*<ngtcp2/"),
    }

    @pytest.mark.parametrize("rule", RULES)
    def test_each_layer_includes_only_what_its_rule_allows(self, rule):
        files, kept_out = (re.compile(pattern) for pattern in LayerIsolationTest.RULES[rule])
        breaking = sorted(name for name, text in EngineSources.read().items() if files.match(name) and kept_out.search(text))
        assert breaking == [], f"These files break the rule that {rule}: {breaking}."

    @pytest.mark.parametrize("library", KEPT_LIBRARIES)
    def test_one_folder_alone_reaches_the_library_that_it_keeps(self, library):
        """No file outside the folder includes a header of the library or names its types, and the headers of the folder that the rest of the engine includes, such as the backend that a plugin adds, reach nothing of it either."""
        path, uses = LayerIsolationTest.KEPT_LIBRARIES[library]
        sources = EngineSources.read()
        outside = {name: text for name, text in sources.items() if not re.match(rf"engine/(?:src|tests)/{path}/", name)}
        header = re.compile(rf'#\s*include\s*"({path}/\w+\.hpp)"')
        reached = LayerIsolationTest.reach_headers(sources, list(outside.values()), header)
        reaching = sorted(name for name in reached.union(outside) if re.search(uses, sources[name]))
        assert reaching == [], f"These files outside `engine/src/{path}`, or headers of it that the rest of the engine includes, reach {library}: {reaching}."

    def test_2d_and_3d_never_depend_on_each_other(self):
        folder = re.compile(r"engine/(?:include/haylen|src|tests|lua/include/haylen/lua|lua/src|lua/tests)/([23]d)/")
        crossing = []
        for name, text in EngineSources.read().items():
            found = folder.match(name)
            if not found:
                continue
            other = "3d" if found.group(1) == "2d" else "2d"
            if re.search(rf'#\s*include\s*"(?:haylen/)?(?:lua/)?{other}/', text):
                crossing.append(name)
        assert crossing == [], f"These files of one dimension include a header of the other: {sorted(crossing)}."

    @staticmethod
    def shader_crossings(name: str, text: str) -> list[str]:
        """The libraries of 3D, whose names end with `3d`, that a shader source of the engine includes from a shader of 2D or a library without a dimension, which build on the libraries without a dimension alone."""
        if name.startswith("engine/shaders/3d/") or PurePosixPath(name).stem.endswith("3d"):
            return []

        return [library for library in LayerIsolationTest.SHADER_INCLUDE.findall(text) if PurePosixPath(library).stem.endswith("3d")]

    def test_the_shaders_of_2d_include_no_library_of_3d(self):
        crossing = sorted(
            f"{name} includes {library}" for name in TrackedFiles.names("engine/shaders") for library in LayerIsolationTest.shader_crossings(name, (Repository.ROOT / name).read_text(encoding="utf-8"))
        )
        assert crossing == [], f"These shaders of 2D or libraries without a dimension include a library of 3D: {crossing}."

    # The plugins, the Lua modules and the generated layers of the contract wire each dimension into the engine, so they are what reaches one from a folder without a dimension: the folders of the plugins and of the Lua modules, the plugin of a context, which lives in the folder of its context, and the generated headers that install the clients and the providers of every context in Lua.
    WIRING = re.compile(
        r"engine/(?:include/haylen|src|lua/include/haylen/lua|lua/src)/(?:(?:[23]d|plugins|modules)/|(?:[a-z0-9]+/)+\w+Plugin\.(?:hpp|cpp)$|(?:ContractClients|ScriptedProviders)\.hpp$)"
    )
    WITHOUT_DIMENSION = re.compile(r"engine/(?:include/haylen|src|lua/include/haylen/lua|lua/src)/")
    DIMENSION_HEADER = re.compile(r'#\s*include\s*"((?:haylen/)?(?:lua/)?[23]d/[^"]+)"')
    # The UI lays out and draws its components through the 2D renderer, which is the one dimension that a folder without one reaches, with the 2D converter of the Lua toolkit for its bindings.
    UI = re.compile(r"engine/(?:include/haylen|src|lua/src)/ui/")
    UI_HEADER = re.compile(r"(?:haylen/)?(?:2d/graphics/|lua/2d/TypeConverter2D\.hpp)")

    @staticmethod
    def reaches_a_dimension(name: str, text: str) -> list[str]:
        """The headers of 2D or 3D that a file of a folder without a dimension includes, besides the 2D graphics that the UI draws through."""
        if not LayerIsolationTest.WITHOUT_DIMENSION.match(name) or LayerIsolationTest.WIRING.match(name):
            return []
        ui = LayerIsolationTest.UI.match(name) is not None
        return [header for header in LayerIsolationTest.DIMENSION_HEADER.findall(text) if not (ui and LayerIsolationTest.UI_HEADER.match(header))]

    def test_the_folders_without_a_dimension_include_no_header_of_2d_or_3d(self):
        reaching = sorted(f"{name} includes {header}" for name, text in EngineSources.read().items() for header in LayerIsolationTest.reaches_a_dimension(name, text))
        assert reaching == [], f"These files of folders without a dimension include a header of 2D or 3D: {reaching}."

    @staticmethod
    def reach_headers(sources: dict[str, str], texts: list[str], header: re.Pattern[str]) -> set[str]:
        """The private headers of a folder that the texts include, directly or through other headers of the folder, which the pattern finds."""
        reached: set[str] = set()
        pending = [path for text in texts for path in header.findall(text)]
        while pending:
            name = f"engine/src/{pending.pop()}"
            if name in reached or name not in sources:
                continue
            reached.add(name)
            pending.extend(header.findall(sources[name]))
        return reached

    # Each subsystem adds the section of its settings to the settings store, so the storage reaches only the core, the paths of files, the store files of the content that its files live in and the services of other contexts through the clients of the contract.
    STORAGE = re.compile(r"engine/(?:include/haylen|src)/storage/")
    STORAGE_HEADER = re.compile(r'#\s*include\s*"((?:haylen/)?[\w/]+\.hpp)"')
    # The storage reaches a platform through the clients of the plugin contract and the answer that those give, which the contract generates too.
    STORAGE_REACH = re.compile(r"(?:haylen/)?(?:(?:core|io|storage|content)/|\w+/\w+Client\.hpp$|platform/Answer\.hpp$)")

    @staticmethod
    def reaches_another_subsystem(name: str, text: str) -> list[str]:
        """The headers of other subsystems that a file of the storage includes."""
        if not LayerIsolationTest.STORAGE.match(name):
            return []
        return [header for header in LayerIsolationTest.STORAGE_HEADER.findall(text) if not LayerIsolationTest.STORAGE_REACH.match(header)]

    def test_the_storage_includes_no_other_subsystem(self):
        reaching = sorted(f"{name} includes {header}" for name, text in EngineSources.read().items() for header in LayerIsolationTest.reaches_another_subsystem(name, text))
        assert reaching == [], f"These files of the storage include a header of another subsystem, which should add a section to the settings store instead: {reaching}."

    @staticmethod
    def engine_sources(build: str) -> list[str]:
        """The sources of the target `haylen-engine` in `engine/src` that the CMake file of the engine lists, for every system interface that a build picks."""
        names = set()
        for block in LayerIsolationTest.ENGINE_SOURCES.finditer(build):
            for word in (block.group(1) or block.group(2)).split():
                for system in LayerIsolationTest.SYSTEM_APIS:
                    names.add("engine/" + word.strip('"').replace("${HAYLEN_SYSTEM_API}", system))
        return sorted(name for name in names if name.startswith("engine/src/"))

    @staticmethod
    def platform_sources(sources: list[str]) -> list[str]:
        """The sources among those of the library of the engine that hold the code of a platform: a source of the runtime in `engine/src/runtime/`, a source of Objective-C or a source in a folder of one platform."""
        return [name for name in sources if name.startswith("engine/src/runtime/") or name.endswith((".m", ".mm")) or LayerIsolationTest.PLATFORM_FOLDERS & set(PurePosixPath(name).parts)]

    def test_the_engine_library_compiles_no_code_of_a_platform(self):
        sources = LayerIsolationTest.engine_sources((Repository.ENGINE / "CMakeLists.txt").read_text(encoding="utf-8"))
        assert len(sources) > 1000
        compiled = LayerIsolationTest.platform_sources(sources)
        assert compiled == [], f"The library of the engine compiles these sources of a platform, which belong in the runtime of their platform in `engine/src/runtime/`: {compiled}."

    @staticmethod
    def reaches_the_runtime(sources: dict[str, str], roots: list[str]) -> list[str]:
        """The headers of the runtime of the platforms in `engine/src/runtime/` that the roots include, directly or through the private headers they include."""
        found = set()
        seen = set()
        pending = [root for root in roots if root in sources]
        while pending:
            name = pending.pop()
            if name in seen:
                continue
            seen.add(name)
            for include in LayerIsolationTest.QUOTED_INCLUDE.findall(sources[name]):
                if include.startswith("runtime/"):
                    found.add(f"{name} includes {include}")
                header = f"engine/src/{include}"
                if header in sources:
                    pending.append(header)
        return sorted(found)

    def test_the_engine_library_includes_no_header_of_the_runtime(self):
        roots = LayerIsolationTest.engine_sources((Repository.ENGINE / "CMakeLists.txt").read_text(encoding="utf-8"))
        assert len(roots) > 1000
        reaching = LayerIsolationTest.reaches_the_runtime(EngineSources.read(), roots)
        assert reaching == [], (
            f"These sources of the library of the engine reach the runtime of the platforms, which should hand the engine what it needs through the setup of the engine or a service instead: {reaching}."
        )
