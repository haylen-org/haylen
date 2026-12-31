from collections.abc import Sequence
from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.tool_status import ToolStatus


class Emscripten:
    """The pinned Emscripten SDK in `.tools/emsdk`, which compiles the web builds of the engine and of apps, and whose Node runs the drivers of the pages that the web checks open. Emscripten keeps no ABI between versions, so a build tree that another version configured builds again from nothing."""

    VERSION = "7.0.0"
    ROOT = Repository.TOOLS / "emsdk"
    REPOSITORY = "https://github.com/emscripten-core/emsdk.git"
    # The file in every web build tree that records the version of Emscripten that configured it.
    MARKER = "emscripten-version.txt"

    @staticmethod
    def emcmake() -> Path:
        """The `emcmake` of the SDK, which runs a CMake command with the toolchain of Emscripten."""
        return Emscripten.ROOT / "upstream" / "emscripten" / ("emcmake.bat" if Host.system() == "windows" else "emcmake")

    @staticmethod
    def emcc() -> Path:
        """The compiler driver of Emscripten, which links the side modules of the engine parts of plugins."""
        return Emscripten.ROOT / "upstream" / "emscripten" / ("emcc.bat" if Host.system() == "windows" else "emcc")

    @staticmethod
    def tool(name: str) -> Path:
        """A tool of the LLVM of the SDK, such as `llvm-nm`."""
        return Emscripten.ROOT / "upstream" / "bin" / Host.executable(name)

    @staticmethod
    def system_libraries(context: ToolingContext, names: Sequence[str]) -> list[Path]:
        """The archives of the system libraries of the SDK by their names, such as `libc++`, as position-independent code, which Emscripten builds once into its cache, the folder of the SDK or the one that `EM_CACHE` names."""
        folder = Emscripten.ROOT / "upstream" / "emscripten"
        suffix = ".bat" if Host.system() == "windows" else ""
        context.process.run([folder / f"embuilder{suffix}", "--pic", "build", *names])
        cache = Path(context.process.capture([folder / f"em-config{suffix}", "CACHE"]).strip())
        return [cache / "sysroot" / "lib" / "wasm32-emscripten" / "pic" / f"{name}.a" for name in names]

    @staticmethod
    def installed_version() -> str | None:
        version = Emscripten.ROOT / "upstream" / "emscripten" / "emscripten-version.txt"
        if not Emscripten.emcmake().is_file() or not version.is_file():
            return None
        return version.read_text(encoding="utf-8").strip().strip('"')

    @staticmethod
    def status() -> ToolStatus:
        """Tells whether the pinned version is installed without installing it. A missing one is no problem, since the first web build installs it."""
        installed = Emscripten.installed_version() == Emscripten.VERSION
        return ToolStatus(name="Emscripten", role=ToolStatus.Role.HOST, version=Emscripten.VERSION, path=Emscripten.emcmake() if installed else None, problem=None)

    @staticmethod
    def install(context: ToolingContext) -> Path:
        """Installs the pinned version unless the SDK holds it already, and returns its `emcmake`. An SDK that holds another version takes the newest list of releases first, and a folder that is no checkout is cloned again, since git would take the checkout of Haylen around it for the one of the SDK."""
        if Emscripten.installed_version() == Emscripten.VERSION:
            return Emscripten.emcmake()

        context.terminal.step(f"Installing Emscripten {Emscripten.VERSION} into `{Repository.shown(Emscripten.ROOT)}`")
        if (Emscripten.ROOT / ".git").exists():
            context.process.run(["git", "fetch", "--depth", "1", "origin", "HEAD"], cwd=Emscripten.ROOT)
            context.process.run(["git", "reset", "--hard", "FETCH_HEAD"], cwd=Emscripten.ROOT)
        else:
            Folders.remove(Emscripten.ROOT)
            context.process.run(["git", "clone", "--depth", "1", Emscripten.REPOSITORY, Emscripten.ROOT])
        script = Emscripten.ROOT / ("emsdk.bat" if Host.system() == "windows" else "emsdk")
        context.process.run([script, "install", Emscripten.VERSION], cwd=Emscripten.ROOT)
        context.process.run([script, "activate", Emscripten.VERSION], cwd=Emscripten.ROOT)
        return Emscripten.emcmake()

    @staticmethod
    def node() -> Path:
        """The Node of the SDK, which runs the drivers of the pages of the web checks."""
        name = "node.exe" if Host.system() == "windows" else "node"
        node = next((Emscripten.ROOT / "node").glob(f"*/bin/{name}"), None)
        if node is None:
            raise MissingToolchainError(
                f'The Emscripten SDK in `{Repository.shown(Emscripten.ROOT)}` holds no Node, which runs the web checks. Install it again with "haylen engine tools --emscripten".'
            )
        return node

    @staticmethod
    def is_stale(folder: Path) -> bool:
        """Tells whether another version of Emscripten configured a web build tree, or one that keeps no record of its version."""
        if not (folder / "CMakeCache.txt").exists():
            return False
        marker = folder / Emscripten.MARKER
        return not marker.is_file() or marker.read_text(encoding="utf-8").strip() != Emscripten.VERSION
