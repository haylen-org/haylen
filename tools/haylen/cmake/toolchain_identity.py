import json
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.tooling_context import ToolingContext


@dataclass(frozen=True)
class ToolchainIdentity:
    """The toolchain that configured a build tree: the version that each of its compilers reports, and for the compilers of Apple, which the same path serves from whichever Xcode the developer folder names, the version and the build of that Xcode with its developer folder. Objects of two toolchains never meet in one tree, since they may disagree on the C++ library and the headers of the SDK."""

    APPLE_COMPILER = "Apple clang"
    # MSVC prints its version only while it compiles, and its folder, such as `MSVC/14.44.35207/bin/Hostx64/x64`, names the version of its tools. Its messages are in English in every tree, which names the prefix of the headers that the configure of a tree reads from them.
    MSVC = "cl"
    MSVC_VERSION_DEPTH = 3

    compilers: dict[str, str | None]
    xcode: str | None = None
    developer: str | None = None

    @staticmethod
    def of(context: ToolingContext, compilers: list[str]) -> ToolchainIdentity:
        """The identity of the toolchain that these compilers belong to on this machine now, where a compiler that is gone has no version."""
        versions = {compiler: ToolchainIdentity.compiler_version(context, Path(compiler)) for compiler in compilers}
        if not any(version and version.startswith(ToolchainIdentity.APPLE_COMPILER) for version in versions.values()):
            return ToolchainIdentity(versions)
        return ToolchainIdentity(versions, ToolchainIdentity.xcode_version(context), context.process.capture(["xcode-select", "--print-path"]).strip())

    @staticmethod
    def compiler_version(context: ToolingContext, compiler: Path) -> str | None:
        """The first line that a compiler reports for its version, which names the compiler and its version and leaves out the system of the machine, so an update of the system keeps the trees."""
        if not compiler.is_file():
            return None
        if compiler.stem.lower() == ToolchainIdentity.MSVC:
            return f"MSVC {compiler.parents[ToolchainIdentity.MSVC_VERSION_DEPTH].name} with its messages in English"
        lines = context.process.capture([compiler, "--version"]).strip().splitlines()
        return lines[0].strip() if lines else ""

    @staticmethod
    def xcode_version(context: ToolingContext) -> str:
        """The version and the build of the Xcode of the developer folder, such as `Xcode 27.2 (27B52)`."""
        try:
            lines = context.process.capture(["xcodebuild", "-version"]).strip().splitlines()
        except BuildError as error:
            raise MissingToolchainError(
                'Builds on a Mac compile with the compilers of Xcode, and "xcodebuild -version" does not answer in the developer folder that "xcode-select --print-path" names. Install Xcode and select it with "sudo xcode-select --switch /Applications/Xcode.app".'
            ) from error
        if len(lines) < 2:
            return " ".join(lines)
        build = lines[1].removeprefix("Build version ").strip()
        return f"{lines[0].strip()} ({build})"

    @staticmethod
    def load(file: Path) -> ToolchainIdentity | None:
        """The identity that a tree recorded, or nothing when it recorded none or its record is damaged."""
        try:
            recorded = json.loads(file.read_text(encoding="utf-8"))
        except OSError, ValueError:
            return None
        if not isinstance(recorded, dict) or not isinstance(recorded.get("compilers"), dict):
            return None
        return ToolchainIdentity(recorded["compilers"], recorded.get("xcode"), recorded.get("developer"))

    def save(self, file: Path) -> None:
        file.write_text(json.dumps({"compilers": self.compilers, "xcode": self.xcode, "developer": self.developer}, indent=2) + "\n", encoding="utf-8")

    def changes(self, current: ToolchainIdentity) -> list[str]:
        """Tells in parts of a sentence how the toolchain of this machine now differs from this recorded one."""
        changed = []
        for compiler, version in self.compilers.items():
            now = current.compilers.get(compiler)
            if now == version:
                continue
            changed.append(f'the compiler `{compiler}` reported "{version}" and now reports "{now}"' if now else f"the compiler `{compiler}` is gone")
        if (self.xcode, self.developer) != (current.xcode, current.developer):
            changed.append(f"{ToolchainIdentity.xcode_text(self)} became {ToolchainIdentity.xcode_text(current)}")
        return changed

    @staticmethod
    def xcode_text(identity: ToolchainIdentity) -> str:
        return f"{identity.xcode} in `{identity.developer}`" if identity.xcode else "no Xcode"
