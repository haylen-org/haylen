import re
from pathlib import PurePosixPath

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources
from tests.support.tracked_files import TrackedFiles


class LayerIsolationTest:
    """The engine reaches SDL only through its platform layer and each graphics API only through its GPU device, so the Lua API never changes with the platform or the graphics API that draws, Recast and Detour stay behind the navigation of 3D, the 3D node tree reaches the other contexts of 3D only through component types, and 2D, 3D and the GPU layers under them stay apart, in their shaders as in their code, so each dimension builds on the GPU layers alone and never on the other, while the folders without a dimension reach none but through the plugins and Lua modules that wire a dimension in and the UI that draws through 2D graphics, and the storage includes no other subsystem, whose settings reach it as sections of the settings store, while the library of the engine compiles no code of a platform and includes no header of the runtime of the platforms, which reaches the engine only through the setup of each engine and the services of the contract. Only the QUIC of the engine reaches the headers of ngtcp2, which the engine builds only where Varn builds its TLS."""

    BACKEND = re.compile(r"engine/(src|tests)/3d/physics/jolt/")
    JOLT = re.compile(r"#\s*include\s*<Jolt/")
    BACKEND_HEADER = re.compile(r'#\s*include\s*"(3d/physics/jolt/\w+\.hpp)"')
    QUIC = re.compile(r"engine/(src|tests)/net/quic/")
    NGTCP2 = re.compile(r"#\s*include\s*<ngtcp2/")
    QUIC_HEADER = re.compile(r'#\s*include\s*"(net/quic/\w+\.hpp)"')
    BOX2D_BACKEND = re.compile(r"engine/(src|tests)/2d/physics/box2d/")
    BOX2D = re.compile(r"#\s*include\s*<box2d/|\bb2[A-Z]\w*")
    BOX2D_BACKEND_HEADER = re.compile(r'#\s*include\s*"(2d/physics/box2d/\w+\.hpp)"')
    ENGINE_SOURCES = re.compile(r"set\(HAYLEN_ENGINE_SOURCES\n(.*?)\n\)|list\(APPEND HAYLEN_ENGINE_SOURCES ([^)]*)\)", re.DOTALL)
    SYSTEM_APIS = ("posix", "windows", "web")
    QUOTED_INCLUDE = re.compile(r'^\s*#\s*(?:include|import)\s*"([^"]+)"', re.MULTILINE)
    # The folders whose code only the runtime of one platform compiles, while the folders `posix`, `windows` and `web` of a context hold the code of the system interface that the build picks.
    PLATFORM_FOLDERS = frozenset({"android", "apple", "headless", "linux", "sdl", "worker"})
    SHADER_INCLUDE = re.compile(r"^\s*@include\s+(\S+)", re.MULTILINE)

    def test_only_the_platform_layer_of_sdl_reaches_sdl(self):
        library = re.compile(r'#\s*(include|import)\s*[<"]SDL3/|\bSDL_\w+\s*\(')
        reaching = [name for name, text in EngineSources.read().items() if not re.match(r"engine/(src|tests)/runtime/sdl/", name) and library.search(text)]
        assert reaching == []

    def test_only_the_gpu_devices_include_the_headers_of_their_graphics_apis(self):
        api = re.compile(r'#\s*(include|import)\s*[<"](Metal/|QuartzCore/CAMetalLayer|d3d1[12]|dxgi|vulkan/|volk\.h|GLES\d?/|GL/|webgpu/)')
        including = [name for name, text in EngineSources.read().items() if not re.match(r"engine/(src|tests)/gpu/", name) and api.search(text)]
        assert including == []

    def test_the_lua_bindings_know_no_host(self):
        binding = re.compile(r"engine/lua/(include|src)/")
        host = re.compile(
            r'#\s*include\s*"(gpu/NullDevice|runtime/(ServiceWindow|NativeWindow|Player|Process|RuntimePlugin)|runtime/(sdl|worker|apple|android|web|windows|linux|posix|headless|native)/)'
        )
        knowing = [name for name, text in EngineSources.read().items() if binding.match(name) and host.search(text)]
        assert knowing == []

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

    def test_the_scan_finds_a_shader_of_2d_that_includes_a_library_of_3d(self):
        assert LayerIsolationTest.shader_crossings("engine/shaders/2d/sprite.glsl", "@include haylen/screen.glsl\n@include haylen/3d/view3d.glsl") == ["haylen/3d/view3d.glsl"]
        assert LayerIsolationTest.shader_crossings("engine/shaders/include/haylen/material.glsl", "@include haylen/3d/tone3d.glsl") == ["haylen/3d/tone3d.glsl"]
        assert LayerIsolationTest.shader_crossings("engine/shaders/include/haylen/3d/post3d.glsl", "@include haylen/3d/view3d.glsl") == []
        assert LayerIsolationTest.shader_crossings("engine/shaders/3d/post/bloom3d.glsl", "@include haylen/screen.glsl\n@include haylen/3d/view3d.glsl") == []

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

    def test_the_scan_finds_a_folder_without_a_dimension_that_reaches_one(self):
        assert LayerIsolationTest.reaches_a_dimension("engine/lua/src/core/SceneBinding.cpp", '#include "haylen/2d/graphics/SceneTransition.hpp"') == ["haylen/2d/graphics/SceneTransition.hpp"]
        assert LayerIsolationTest.reaches_a_dimension("engine/src/debug/Stats.cpp", '#include "haylen/lua/2d/TypeConverter2D.hpp"') == ["haylen/lua/2d/TypeConverter2D.hpp"]
        assert LayerIsolationTest.reaches_a_dimension("engine/src/ui/Widgets.cpp", '#include "haylen/2d/graphics/Shape.hpp"') == []
        assert LayerIsolationTest.reaches_a_dimension("engine/src/ui/Widgets.cpp", '#include "haylen/2d/physics/World2D.hpp"') == ["haylen/2d/physics/World2D.hpp"]
        assert LayerIsolationTest.reaches_a_dimension("engine/src/plugins/BuiltInPlugins.cpp", '#include "haylen/3d/physics/Physics3DPlugin.hpp"') == []
        assert LayerIsolationTest.reaches_a_dimension("engine/src/debug/DebugPlugin.cpp", '#include "haylen/2d/graphics/Renderer2D.hpp"') == []
        assert LayerIsolationTest.reaches_a_dimension("engine/src/debug/DebugPluginState.cpp", '#include "haylen/2d/graphics/Renderer2D.hpp"') == ["haylen/2d/graphics/Renderer2D.hpp"]
        assert LayerIsolationTest.reaches_a_dimension("engine/lua/src/2d/graphics/SpriteBinding.cpp", '#include "haylen/2d/graphics/Sprite.hpp"') == []
        assert LayerIsolationTest.reaches_a_dimension("engine/lua/include/haylen/lua/ScriptedProviders.hpp", '#include "haylen/lua/2d/tiled/ScriptedMaps2DProvider.hpp"') == []

    def test_gpu_and_graphics_depend_on_no_dimension(self):
        folder = re.compile(r"engine/(?:include/haylen|src)/(?:gpu|graphics)/")
        dimension = re.compile(r'#\s*include\s*"(?:haylen/)?[23]d/')
        depending = sorted(name for name, text in EngineSources.read().items() if folder.match(name) and dimension.search(text))
        assert depending == [], f"These files of the GPU devices or of graphics include a header of 2D or 3D: {depending}."

    def test_2d_and_3d_reach_graphics_through_its_public_headers(self):
        # A renderer of a plugin sees only the public headers of graphics, so the built-in renderers take nothing more.
        folder = re.compile(r"engine/(?:src|tests)/[23]d/")
        private = re.compile(r'#\s*include\s*"graphics/')
        reaching = sorted(name for name, text in EngineSources.read().items() if folder.match(name) and private.search(text))
        assert reaching == [], f"These files of 2D or 3D include a private header of graphics: {reaching}."

    def test_the_3d_renderer_depends_on_no_physics_or_navigation(self):
        folder = re.compile(r"engine/(?:include/haylen|src)/3d/graphics/")
        simulation = re.compile(r'#\s*include\s*"(?:haylen/)?3d/(?:physics|navigation)/')
        depending = sorted(name for name, text in EngineSources.read().items() if folder.match(name) and simulation.search(text))
        assert depending == [], f"These files of the 3D renderer include a header of physics or navigation: {depending}."

    def test_the_3d_node_tree_names_no_other_3d_context(self):
        # The contexts of 3D reach the node tree through its component types, so the tree itself never includes one of them.
        folder = re.compile(r"engine/(?:include/haylen|src)/3d/nodes/")
        other = re.compile(r'#\s*include\s*"(?:haylen/)?3d/(?!nodes/)')
        depending = sorted(name for name, text in EngineSources.read().items() if folder.match(name) and other.search(text))
        assert depending == [], f"These files of the 3D node tree include a header of another 3D context: {depending}."

    def test_only_the_private_parts_of_3d_navigation_reach_recast_and_detour(self):
        library = re.compile(r'#\s*include\s*[<"](?:Recast|Detour)\w*\.h[>"]')
        reaching = sorted(name for name, text in EngineSources.read().items() if not name.startswith("engine/src/3d/navigation/") and library.search(text))
        assert reaching == [], f"These files outside the private parts of 3D navigation include a header of Recast or Detour: {reaching}."

    def test_only_the_jolt_backend_reaches_the_headers_of_jolt(self):
        """The headers of Jolt hold inline SIMD code, so only the backend of Jolt and its tests include them, and the headers of the backend that the rest of the engine includes reach nothing of Jolt."""
        sources = EngineSources.read()
        including = sorted(name for name, text in sources.items() if not LayerIsolationTest.BACKEND.match(name) and LayerIsolationTest.JOLT.search(text))
        assert including == [], f"These files outside the backend of Jolt include a header of Jolt: {including}."

        outside = [text for name, text in sources.items() if not LayerIsolationTest.BACKEND.match(name)]
        reached = LayerIsolationTest.reach_headers(sources, outside, LayerIsolationTest.BACKEND_HEADER)
        reaching = sorted(name for name in reached if LayerIsolationTest.JOLT.search(sources[name]))
        assert reaching == [], f"These headers of the backend of Jolt, which the rest of the engine includes, include a header of Jolt: {reaching}."

    def test_only_the_box2d_backend_reaches_box2d(self):
        """Box2D is the built-in backend of 2D physics behind `Backend2D`, so only that backend and its tests include the headers of Box2D or name its types, and the headers of the backend that the rest of the engine includes, such as the one that the plugin of 2D physics adds, reach nothing of Box2D."""
        sources = EngineSources.read()
        including = sorted(name for name, text in sources.items() if not LayerIsolationTest.BOX2D_BACKEND.match(name) and LayerIsolationTest.BOX2D.search(text))
        assert including == [], f"These files outside the backend of Box2D include a header of Box2D or name its types: {including}."

        outside = [text for name, text in sources.items() if not LayerIsolationTest.BOX2D_BACKEND.match(name)]
        reached = LayerIsolationTest.reach_headers(sources, outside, LayerIsolationTest.BOX2D_BACKEND_HEADER)
        reaching = sorted(name for name in reached if LayerIsolationTest.BOX2D.search(sources[name]))
        assert reaching == [], f"These headers of the backend of Box2D, which the rest of the engine includes, include a header of Box2D or name its types: {reaching}."

    def test_only_quic_reaches_the_headers_of_ngtcp2(self):
        """The engine builds ngtcp2 only where Varn builds its TLS, so only its QUIC and the tests of QUIC include the headers of ngtcp2, and the headers of QUIC that the rest of the engine includes, such as the codecs of HTTP/3, reach nothing of ngtcp2."""
        sources = EngineSources.read()
        including = sorted(name for name, text in sources.items() if not LayerIsolationTest.QUIC.match(name) and LayerIsolationTest.NGTCP2.search(text))
        assert including == [], f"These files outside the QUIC of the engine include a header of ngtcp2: {including}."

        outside = [text for name, text in sources.items() if not LayerIsolationTest.QUIC.match(name)]
        reached = LayerIsolationTest.reach_headers(sources, outside, LayerIsolationTest.QUIC_HEADER)
        reaching = sorted(name for name in reached if LayerIsolationTest.NGTCP2.search(sources[name]))
        assert reaching == [], f"These headers of QUIC, which the rest of the engine includes, include a header of ngtcp2: {reaching}."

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

    def test_the_public_headers_of_xr_include_no_platform_framework(self):
        framework = re.compile(r'#\s*(?:include|import)\s*[<"](?:SwiftUI/|ARKit/|RealityKit/|CompositorServices/|jni\.h|openxr/)')
        including = sorted(name for name, text in EngineSources.read().items() if name.startswith("engine/include/haylen/xr/") and framework.search(text))
        assert including == [], f"These public headers of XR include a framework of a platform: {including}."

    # Each subsystem adds the section of its settings to the settings store, so the storage reaches only the core, the paths of files, the store files of the content that its files live in and the services of other contexts through the clients of the contract.
    STORAGE = re.compile(r"engine/(?:include/haylen|src)/storage/")
    STORAGE_HEADER = re.compile(r'#\s*include\s*"((?:haylen/)?[\w/]+\.hpp)"')
    STORAGE_REACH = re.compile(r"(?:haylen/)?(?:(?:core|io|storage|content)/|\w+/\w+Client\.hpp$)")

    @staticmethod
    def reaches_another_subsystem(name: str, text: str) -> list[str]:
        """The headers of other subsystems that a file of the storage includes."""
        if not LayerIsolationTest.STORAGE.match(name):
            return []
        return [header for header in LayerIsolationTest.STORAGE_HEADER.findall(text) if not LayerIsolationTest.STORAGE_REACH.match(header)]

    def test_the_storage_includes_no_other_subsystem(self):
        reaching = sorted(f"{name} includes {header}" for name, text in EngineSources.read().items() for header in LayerIsolationTest.reaches_another_subsystem(name, text))
        assert reaching == [], f"These files of the storage include a header of another subsystem, which should add a section to the settings store instead: {reaching}."

    def test_the_scan_finds_a_file_of_the_storage_that_reaches_another_subsystem(self):
        assert LayerIsolationTest.reaches_another_subsystem("engine/src/storage/Preferences.cpp", '#include "haylen/audio/Mixer.hpp"') == ["haylen/audio/Mixer.hpp"]
        assert LayerIsolationTest.reaches_another_subsystem("engine/include/haylen/storage/Preferences.hpp", '#include "haylen/platform/Window.hpp"') == ["haylen/platform/Window.hpp"]
        assert LayerIsolationTest.reaches_another_subsystem("engine/src/storage/UserStorage.cpp", '#include "content/StoreFile.hpp"\n#include "haylen/core/Json.hpp"') == []
        assert LayerIsolationTest.reaches_another_subsystem("engine/src/ui/Ui.cpp", '#include "haylen/audio/Mixer.hpp"') == []
        assert LayerIsolationTest.reaches_another_subsystem("engine/src/storage/StoragePlugin.cpp", '#include "haylen/platform/BackgroundHoldsClient.hpp"') == []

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

    def test_the_scan_finds_a_source_of_a_platform_in_the_engine_library(self):
        sources = [
            "engine/src/content/posix/StoreFile.cpp",
            "engine/src/platform/native/web/LibraryLoader.cpp",
            "engine/src/runtime/web/AudioOutput.cpp",
            "engine/src/net/linux/Network.cpp",
            "engine/src/platform/apple/HaylenPlacement.mm",
        ]
        assert LayerIsolationTest.platform_sources(sources) == ["engine/src/runtime/web/AudioOutput.cpp", "engine/src/net/linux/Network.cpp", "engine/src/platform/apple/HaylenPlacement.mm"]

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

    def test_the_scan_finds_a_source_of_the_engine_that_reaches_the_runtime(self):
        build = "set(HAYLEN_ENGINE_SOURCES\n  src/platform/EnginePlatform.cpp\n)\nlist(APPEND HAYLEN_ENGINE_SOURCES src/platform/${HAYLEN_SYSTEM_API}/ExecutableFolder.cpp)\nadd_library(haylen-runtime STATIC src/runtime/Player.cpp)\n"
        assert LayerIsolationTest.engine_sources(build) == [
            "engine/src/platform/EnginePlatform.cpp",
            "engine/src/platform/posix/ExecutableFolder.cpp",
            "engine/src/platform/web/ExecutableFolder.cpp",
            "engine/src/platform/windows/ExecutableFolder.cpp",
        ]
        sources = {
            "engine/src/platform/EnginePlatform.cpp": '#include "platform/EnginePlatform.hpp"\n',
            "engine/src/platform/EnginePlatform.hpp": '#include "platform/NativeOverlays.hpp"\n#include "runtime/NativeWindow.hpp"\n',
            "engine/src/platform/NativeOverlays.hpp": "",
            "engine/src/runtime/Player.cpp": '#include "runtime/Process.hpp"\n',
        }
        assert LayerIsolationTest.reaches_the_runtime(sources, ["engine/src/platform/EnginePlatform.cpp"]) == ["engine/src/platform/EnginePlatform.hpp includes runtime/NativeWindow.hpp"]
