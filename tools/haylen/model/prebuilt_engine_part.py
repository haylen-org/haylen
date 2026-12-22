import hashlib
import json
from collections.abc import Mapping
from dataclasses import dataclass
from enum import StrEnum
from pathlib import Path
from types import MappingProxyType

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.core.version import Version
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment


@dataclass(frozen=True, kw_only=True)
class PrebuiltEnginePart:
    """The prebuilt binaries of the engine part of a plugin, which `haylen plugin package` writes into a folder with `haylen-engine-part.json`: the version of the plugin contract of the SDK that built them, which only an engine of that version runs, the id, version and entry of the plugin, and one slice for each target, kind and set of architectures. A static slice is one object whose only global symbol is the entry, or on the web an archive whose other global symbols lie in the namespace of the plugin, and a shared slice exports the entry alone."""

    FILE = "haylen-engine-part.json"
    FORMAT = 1

    class Kind(StrEnum):
        """A static library that apps link in, or a shared library that the players load and that Windows apps load beside their executable."""

        STATIC = "static"
        SHARED = "shared"

    @dataclass(frozen=True, kw_only=True)
    class Slice:
        """The binary of one kind for the architectures of one target, with the import library of a DLL, each with the SHA-256 that the packaging recorded, and paths relative to the folder of the binaries."""

        system: str
        environment: TargetEnvironment
        architectures: Mapping[str, str]
        toolchain: str
        minimum_system_version: str
        kind: PrebuiltEnginePart.Kind
        file: str
        sha256: str
        import_library: str | None = None
        import_sha256: str | None = None

        @staticmethod
        def parse(entry: Mapping[str, object]) -> PrebuiltEnginePart.Slice:
            return PrebuiltEnginePart.Slice(
                system=str(entry["system"]),
                environment=TargetEnvironment(entry["environment"]),
                architectures=MappingProxyType({str(name): str(abi) for name, abi in dict(entry["architectures"]).items()}),
                toolchain=str(entry["toolchain"]),
                minimum_system_version=str(entry["minimumSystemVersion"]),
                kind=PrebuiltEnginePart.Kind(entry["kind"]),
                file=str(entry["file"]),
                sha256=str(entry["sha256"]),
                import_library=None if "importLibrary" not in entry else str(entry["importLibrary"]),
                import_sha256=None if "importLibrarySha256" not in entry else str(entry["importLibrarySha256"]),
            )

        @staticmethod
        def of(target: Target, kind: PrebuiltEnginePart.Kind, folder: Path, file: Path, import_library: Path | None = None) -> PrebuiltEnginePart.Slice:
            """The slice of a file that the packaging wrote into `folder` for the architectures of a target, with the SHA-256 of its files."""
            return PrebuiltEnginePart.Slice(
                system=target.system,
                environment=target.environment,
                architectures=target.architectures,
                toolchain=target.toolchain,
                minimum_system_version=target.minimum_system_version,
                kind=kind,
                file=file.relative_to(folder).as_posix(),
                sha256=PrebuiltEnginePart.digest(file),
                import_library=None if import_library is None else import_library.relative_to(folder).as_posix(),
                import_sha256=None if import_library is None else PrebuiltEnginePart.digest(import_library),
            )

        @property
        def text(self) -> str:
            """The slice in one phrase, such as `ios-arm64-simulator static`, which messages name it by."""
            return f"{self.system}-{'-'.join(self.architectures)}-{self.environment.value} {self.kind.value}"

        def serves(self, target: Target) -> bool:
            """Whether the slice holds the one architecture of a target, such as the target of a resolved project, with its binary interface, for its system, environment and toolchain."""
            same = (self.system, self.environment, self.toolchain) == (target.system, target.environment, target.toolchain)
            return same and self.architectures.get(target.architecture) == target.abi

        def replaces(self, other: PrebuiltEnginePart.Slice) -> bool:
            """Whether a new slice takes the place of another one, which holds the same kind for the same system, environment and toolchain and shares an architecture with it."""
            same = (self.system, self.environment, self.toolchain, self.kind) == (other.system, other.environment, other.toolchain, other.kind)
            return same and bool(set(self.architectures) & set(other.architectures))

        def describe(self) -> dict[str, object]:
            described: dict[str, object] = {
                "system": self.system,
                "environment": self.environment.value,
                "architectures": dict(self.architectures),
                "toolchain": self.toolchain,
                "minimumSystemVersion": self.minimum_system_version,
                "kind": self.kind.value,
                "file": self.file,
                "sha256": self.sha256,
            }
            if self.import_library is not None:
                described["importLibrary"] = self.import_library
                described["importLibrarySha256"] = self.import_sha256
            return described

    folder: Path
    contract: int
    id: str
    version: Version
    entries: tuple[str, ...]
    slices: tuple[PrebuiltEnginePart.Slice, ...]

    @staticmethod
    def load(folder: Path) -> PrebuiltEnginePart:
        """Reads `haylen-engine-part.json` of a folder of prebuilt binaries, failing with a plain sentence on a file that is missing, damaged or written by another version of Haylen."""
        path = folder / PrebuiltEnginePart.FILE
        origin = Repository.shown(path)
        if not path.is_file():
            raise InvalidManifestError(
                f'The folder `{Repository.shown(folder)}` of prebuilt binaries has no "{PrebuiltEnginePart.FILE}". Package the engine part again with "haylen plugin package".', origin=origin
            )
        try:
            document = json.loads(path.read_text(encoding="utf-8"))
        except OSError, json.JSONDecodeError:
            raise DamagedFileError(f'The file `{origin}` is damaged. Package the engine part again with "haylen plugin package".') from None
        if SchemaValidator.of("haylen-engine-part.schema.json").problems(document):
            raise DamagedFileError(f'The file `{origin}` is damaged or was written by another version of Haylen. Package the engine part again with "haylen plugin package".')
        return PrebuiltEnginePart(
            folder=folder.resolve(),
            contract=int(document["contract"]),
            id=str(document["id"]),
            version=Version.parse(document["version"]),
            entries=tuple(str(entry) for entry in document["entries"]),
            slices=tuple(PrebuiltEnginePart.Slice.parse(entry) for entry in document["slices"]),
        )

    @staticmethod
    def digest(path: Path) -> str:
        hashed = hashlib.sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda: stream.read(1 << 20), b""):
                hashed.update(chunk)
        return hashed.hexdigest()

    @property
    def origin(self) -> str:
        return Repository.shown(self.folder / PrebuiltEnginePart.FILE)

    def path(self, name: str) -> Path:
        return self.folder / name

    def with_slices(self, slices: tuple[PrebuiltEnginePart.Slice, ...]) -> PrebuiltEnginePart:
        """The binaries with new slices, which take the place of the slices they replace."""
        kept = tuple(known for known in self.slices if not any(slice.replaces(known) for slice in slices))
        return PrebuiltEnginePart(folder=self.folder, contract=self.contract, id=self.id, version=self.version, entries=self.entries, slices=(*kept, *slices))

    def check(self, slice: PrebuiltEnginePart.Slice) -> None:
        """Fails when a file of a slice is missing or holds other bytes than the packaging recorded."""
        files = [(slice.file, slice.sha256)]
        if slice.import_library is not None and slice.import_sha256 is not None:
            files.append((slice.import_library, slice.import_sha256))
        for name, expected in files:
            path = self.path(name)
            if not path.is_file():
                raise InvalidManifestError(
                    f'The prebuilt engine part of the plugin "{self.id}" lacks `{Repository.shown(path)}`, which `{self.origin}` lists. Package it again with "haylen plugin package".',
                    origin=self.origin,
                )
            if PrebuiltEnginePart.digest(path) != expected:
                raise DamagedFileError(
                    f'The file `{Repository.shown(path)}` of the prebuilt engine part of the plugin "{self.id}" holds other bytes than `{self.origin}` recorded. Package it again with "haylen plugin package".'
                )

    def write(self) -> None:
        document = {
            "format": PrebuiltEnginePart.FORMAT,
            "contract": self.contract,
            "id": self.id,
            "version": self.version.text,
            "entries": list(self.entries),
            "slices": [slice.describe() for slice in self.slices],
        }
        (self.folder / PrebuiltEnginePart.FILE).write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")
