import os
import shutil
from collections.abc import Mapping, Sequence
from pathlib import Path
from types import MappingProxyType

from haylen.cmake.failed_steps import FailedSteps
from haylen.cmake.toolchain_identity import ToolchainIdentity
from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.product_folders import ProductFolders
from haylen.toolchains.emscripten import Emscripten


class CMakeTree:
    """A CMake build tree that a command configures, builds and installs. It records that CMake configured and generated it only once a configure succeeded, so a tree whose configure failed configures again instead of building, and it records the toolchain that configured it, so a tree whose toolchain changed starts again from nothing."""

    CONFIGURED = "haylen-configured.txt"
    TOOLCHAIN = "haylen-toolchain.json"
    COMPILERS = ("CMAKE_C_COMPILER", "CMAKE_CXX_COMPILER")
    # Apps and plugins use no C++ modules, like the engine, so their trees compile without the scan for modules, which CMake would pair with a module `std` read from the standard library that it finds, the one of the host even for a cross compiler such as the one of the Android NDK.
    WITHOUT_MODULE_SCAN = "-DCMAKE_CXX_SCAN_FOR_MODULES=OFF"
    # The file in the tree that gives CMake the launchers of the compiles, such as a compiler cache, and the variables of the environment that name them.
    LAUNCHER_FILE = "haylen-launchers.cmake"
    LAUNCHERS = tuple(f"CMAKE_{language}_COMPILER_LAUNCHER" for language in ("C", "CXX", "OBJC", "OBJCXX"))
    # The Microsoft compiler writes the line of each header that "/showIncludes" prints, whose prefix Ninja reads the dependencies of an object from, in the language and the code page of its installation, which the prefix that CMake detects as text never matches for a language with accents, so every tree asks it for English, the language that Microsoft documents "VSLANG" with.
    MICROSOFT_LANGUAGE = MappingProxyType({"VSLANG": "1033"})

    def __init__(self, context: ToolingContext, folder: Path) -> None:
        self.context = context
        self.folder = folder

    @staticmethod
    def of_product(context: ToolingContext, folders: ProductFolders) -> CMakeTree:
        """The tree of a product whose backend builds it with CMake, in the build folder of the product."""
        return CMakeTree(context, folders.build / "cmake")

    @staticmethod
    def cpm_cache(environment: Mapping[str, str]) -> str:
        """The folder where CPM keeps the sources of the dependencies, which every tree shares."""
        return environment.get("CPM_SOURCE_CACHE", str(Repository.ROOT / ".cache" / "cpm"))

    @staticmethod
    def generator() -> list[str]:
        """Ninja, or the default generator on Windows without Ninja."""
        return ["-G", "Ninja"] if os.name != "nt" or shutil.which("ninja") else []

    @property
    def configured(self) -> bool:
        return (self.folder / CMakeTree.CONFIGURED).is_file()

    def configure(self, command: Sequence[object], env: Mapping[str, str] | None = None) -> None:
        self.folder.mkdir(parents=True, exist_ok=True)
        (self.folder / CMakeTree.CONFIGURED).unlink(missing_ok=True)
        launchers, probed = self.launchers(env)
        if launchers:
            place = command.index("cmake") + 1
            command = [*command[:place], "-C", self.write_launchers(launchers), *command[place:]]
        self.context.process.run(command, env=self.environment(probed))
        compilers = [compiler for compiler in map(self.cache_value, CMakeTree.COMPILERS) if compiler]
        ToolchainIdentity.of(self.context, compilers).save(self.folder / CMakeTree.TOOLCHAIN)
        (self.folder / CMakeTree.CONFIGURED).write_text("", encoding="utf-8")

    def launchers(self, env: Mapping[str, str] | None) -> tuple[dict[str, str], Mapping[str, str] | None]:
        """Takes the launchers of the compiles out of the environment of a configure, and returns both. CMake would hand those of its environment to the probes of the compiler too, and a compiler cache answers a probe with what the compiler printed when another tree stored it, whose folders of system headers are not those of this tree."""
        named = env if env is not None else self.context.environment
        launchers = {name: named[name] for name in CMakeTree.LAUNCHERS if named.get(name)}
        if not launchers:
            return {}, env
        return launchers, {name: value for name, value in named.items() if name not in launchers}

    def write_launchers(self, launchers: Mapping[str, str]) -> Path:
        """Writes the launchers into a file that fills the cache of the tree before its project, whose compiles alone read them from there, and which, unlike an option, names one of a language that the project lacks without a warning."""
        file = self.folder / CMakeTree.LAUNCHER_FILE
        lines = [f'set({name} [==[{value}]==] CACHE STRING "The launcher of the compiles.")\n' for name, value in launchers.items()]
        file.write_text("".join(lines), encoding="utf-8")
        return file

    def configure_for_web(self, command: Sequence[object], env: Mapping[str, str] | None = None) -> None:
        """Configures a web build tree through `emcmake` of the pinned Emscripten, deleting the tree first when another version configured it, and records the version once the configure succeeded."""
        emcmake = Emscripten.install(self.context)
        if Emscripten.is_stale(self.folder):
            Folders.remove(self.folder)
        self.configure([emcmake, *command], env)
        (self.folder / Emscripten.MARKER).write_text(Emscripten.VERSION, encoding="utf-8")

    def build(self, targets: Sequence[str], configuration: str, *arguments: str) -> None:
        """Builds the targets, or every one of the tree without a name, with the arguments of its native build tool. With `--keep-going` a tree of Ninja builds everything that no failed step stops and then fails with the name of each one, while the build tools of the other generators stop as they do by themselves."""
        command: list[object] = ["cmake", "--build", self.folder, "--config", configuration, "--parallel", str(self.context.jobs)]
        if targets:
            command += ["--target", *targets]
        if not self.context.keep_going or not (self.folder / "build.ninja").is_file():
            native = ["--", *arguments] if arguments else []
            self.context.process.run([*command, *native], env=self.environment(None))
            return

        failed = FailedSteps(self.folder)
        try:
            self.context.process.run([*command, "--", "-k", "0", *arguments], env=self.environment(None), read=failed.read)
        except BuildError as error:
            names = failed.names()
            if not names:
                raise
            place = "the output above" if self.context.terminal.verbose else f"`{Repository.shown(self.context.terminal.log)}`"
            message = f'The build in `{Repository.shown(self.folder)}` went on to its end, and {len(names)} of its steps failed, which follow. Search {place} for "FAILED:" to see why.'
            raise BuildError(message, details="\n".join(names)) from error

    def install(self, component: str, prefix: Path, configuration: str) -> None:
        self.context.process.run(["cmake", "--install", self.folder, "--config", configuration, "--component", component, "--prefix", prefix], env=self.environment(None))

    def environment(self, env: Mapping[str, str] | None) -> Mapping[str, str] | None:
        """The environment of the tools of the tree, the one given or else the one of the command, in which the Microsoft compiler of a Windows machine writes its messages in English whatever the language of its installation."""
        if Host.system() != "windows":
            return env
        return {**(env if env is not None else self.context.environment), **CMakeTree.MICROSOFT_LANGUAGE}

    def holds_compiler(self, compilers: tuple[Path, Path] | None) -> bool:
        """Tells whether CMake configured the tree with these C and C++ compilers, or with any for nothing, which a tree keeps for good, since CMake cannot switch the compilers of a tree. The cache names the compiler of each language of the project alone."""
        if compilers is None:
            return True
        held = [(self.cache_value(name), compiler.as_posix()) for name, compiler in zip(CMakeTree.COMPILERS, compilers, strict=True)]
        named = [(value, compiler) for value, compiler in held if value is not None]
        return bool(named) and all(value == compiler for value, compiler in named)

    def clear_for(self, compilers: tuple[Path, Path] | None, toolchain: Path | None = None) -> None:
        """Removes a tree that the next configure starts again from nothing, with the sentence that says why: a tree of other compilers than these, since CMake cannot switch the compilers of a tree, a tree of another toolchain file than the one given, such as the one of another NDK, a tree whose toolchain changed since it was configured, such as another Xcode behind the same compilers, and a tree that keeps no record of its toolchain."""
        reason = self.stale_reason(compilers, toolchain)
        if reason is None:
            return
        self.context.terminal.note(f"{reason}, so it configures again from nothing.")
        Folders.remove(self.folder)

    def stale_reason(self, compilers: tuple[Path, Path] | None, toolchain: Path | None) -> str | None:
        if not (self.folder / "CMakeCache.txt").is_file():
            return None
        shown = Repository.shown(self.folder)
        if not self.holds_compiler(compilers):
            return f"The build tree `{shown}` was configured with other compilers than `{compilers[1]}`"
        if toolchain is not None and self.cache_value("CMAKE_TOOLCHAIN_FILE") != toolchain.as_posix():
            return f"The build tree `{shown}` was configured with another toolchain than `{toolchain}`"

        recorded = ToolchainIdentity.load(self.folder / CMakeTree.TOOLCHAIN)
        if recorded is None:
            return f"The build tree `{shown}` keeps no record of the toolchain that configured it"
        changes = recorded.changes(ToolchainIdentity.of(self.context, list(recorded.compilers)))
        if not changes:
            return None
        return f"The toolchain of the build tree `{shown}` changed since it was configured: {', and '.join(changes)}"

    def cache_value(self, name: str) -> str | None:
        """Returns a value of the cache of the tree, or nothing when the tree has no cache or the cache lacks it."""
        cache = self.folder / "CMakeCache.txt"
        if not cache.is_file():
            return None
        for line in cache.read_text(encoding="utf-8").splitlines():
            key, _, value = line.partition("=")
            if key.split(":")[0] == name:
                return value
        return None
