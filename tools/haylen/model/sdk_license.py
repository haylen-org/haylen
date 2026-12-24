import json
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository


@dataclass(frozen=True, kw_only=True)
class SdkLicense:
    """The license of a library that a slice of an SDK carries: the name of the library, the SPDX name of its license, the file with its text relative to the SDK folder, and what brings it into a program, the libraries of the slice or the tools of the build machine and the optional plugins of the engine, by their names."""

    # The folder of an installed engine that holds the texts and the index that lists them.
    FOLDER = Path("share") / "haylen" / "licenses"
    INDEX = "haylen-licenses.json"

    name: str
    license: str
    file: str
    libraries: tuple[str, ...]
    plugins: tuple[str, ...]

    @staticmethod
    def installed(folder: Path, root: Path) -> tuple[SdkLicense, ...]:
        """The licenses that an engine installed into a folder lists, with their files relative to the SDK folder `root`."""
        texts = folder / SdkLicense.FOLDER
        index = texts / SdkLicense.INDEX
        if not index.is_file():
            raise BuildError(f'The SDK installed into `{Repository.shown(folder)}` holds no "{SdkLicense.INDEX}", so its install did not finish. Build the SDK again.')
        entries = json.loads(index.read_text(encoding="utf-8"))
        return tuple(SdkLicense.parse({**entry, "file": (texts / entry["file"]).relative_to(root).as_posix()}) for entry in entries)

    @staticmethod
    def parse(entry: Mapping[str, object]) -> SdkLicense:
        return SdkLicense(name=str(entry["name"]), license=str(entry["license"]), file=str(entry["file"]), libraries=tuple(entry["libraries"]), plugins=tuple(entry["plugins"]))

    def describe(self) -> dict[str, object]:
        return {"name": self.name, "license": self.license, "file": self.file, "libraries": list(self.libraries), "plugins": list(self.plugins)}
