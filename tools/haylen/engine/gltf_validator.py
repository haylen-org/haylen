import json
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.gltf_samples import GltfSamples
from haylen.toolchains.download import Download


class GltfValidator:
    """The pinned official validator of glTF, which checks the files that the engine and the tooling write. The archive of its release for this machine unpacks into `.tools/gltf-validator-<version>`."""

    VERSION = "2.0.0-dev.3.10"
    RELEASES = "https://github.com/KhronosGroup/glTF-Validator/releases/download"
    FOLDER = Repository.TOOLS / f"gltf-validator-{VERSION}"
    # The end of the name of the archive of each system with its SHA-256, whose programs of macOS and Windows run on machines of both architectures and the one of Linux on x86-64 alone.
    ARCHIVES: ClassVar[dict[str, tuple[str, str]]] = {
        "macos": ("macos64.tar.xz", "bce89ceea00b4d3191a8779018f41744b84a4539b127465d63ba83ad0f243fef"),
        "linux": ("linux64.tar.xz", "168eba887964125abe17ae97899b38d0b3cfd73c266c78424c194929ddcbc522"),
        "windows": ("win64.zip", "c5068f51205deedc28acc3529ee7e11ee60e853454f673093398eba80142202c"),
    }
    # The validator stops at a hundred issues of a file unless its settings lift the bound, and an error may come after them.
    SETTINGS = "max-issues: 0\n"
    REPORT = ".report.json"
    SECONDS = 3600

    def __init__(self, context: ToolingContext, program: Path) -> None:
        self.context = context
        self.program = program

    @staticmethod
    def download(context: ToolingContext) -> GltfValidator:
        """The validator, which the first call downloads."""
        system = Host.system()
        if system not in GltfValidator.ARCHIVES or (system == "linux" and Host.architecture() != "x86_64"):
            raise UnsupportedTargetError(
                f'The official validator of glTF has no release for "{system}" on "{Host.architecture()}". Run the proof of glTF on macOS, on Windows or on an x86-64 Linux machine.'
            )
        name, sha256 = GltfValidator.ARCHIVES[system]
        program = GltfValidator.FOLDER / Host.executable("gltf_validator")
        if not program.is_file():
            url = f"{GltfValidator.RELEASES}/{GltfValidator.VERSION}/gltf_validator-{GltfValidator.VERSION}-{name}"
            Download.archive(url, sha256, GltfValidator.FOLDER, program, "", context.terminal)
        return GltfValidator(context, program)

    def check(self, folder: Path, settings: Path) -> list[str]:
        """Checks every glTF file of a folder and its folders, writes a report beside each one and returns a sentence for each file with errors. The settings of the validator go into the file `settings`."""
        files = sorted(file for file in folder.rglob("*") if file.suffix in GltfSamples.SUFFIXES)
        if not files:
            return []
        settings.write_text(GltfValidator.SETTINGS, encoding="utf-8")
        answer = self.context.process.attempt([self.program, "-m", "-c", settings, folder], seconds=GltfValidator.SECONDS)
        reports = {file: file.with_name(file.name + GltfValidator.REPORT) for file in files}
        if not all(report.is_file() for report in reports.values()):
            raise BuildError(f"The validator of glTF did not check every file of `{Repository.shown(folder)}`. Its output follows.", details=answer.text + answer.error_text)
        problems = [GltfValidator.problem(file, json.loads(report.read_text(encoding="utf-8"))["issues"]) for file, report in reports.items()]
        return [problem for problem in problems if problem is not None]

    @staticmethod
    def problem(file: Path, issues: dict[str, object]) -> str | None:
        count = issues["numErrors"]
        if count == 0:
            return None
        first = next(message for message in issues["messages"] if message["severity"] == 0)
        return f'The validator finds {count} error{"s" if count > 1 else ""} in `{Repository.shown(file)}`, the first one "{first["code"]}" at "{first.get("pointer", "/")}": {first["message"]}'
