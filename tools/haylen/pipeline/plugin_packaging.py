import json
import shutil
from dataclasses import dataclass
from pathlib import Path

from haylen.contract.contract_description import ContractDescription
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.operation import Operation
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_part import PluginPart
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.resolution.app_plugins import AppPlugins
from haylen.sdk.release_sdks import ReleaseSdks


@dataclass(frozen=True)
class PluginPackaging:
    """Writes the distributable copy of a plugin whose engine part ships as prebuilt binaries instead of its source: the files of the plugin without the folder of the CMake project of its engine part, whose place the binaries take with `haylen-engine-part.json`, and a `plugin.json` whose engine part names them. The backend of each target builds the binaries with the SDK of the current engine sources in its Release configuration, which `ReleaseSdks` builds first where no installed SDK holds it, and a later run for another target into the same folder adds its slices to the ones of the same plugin version, contract version and entries."""

    context: ToolingContext
    registry: BackendRegistry

    def package(self, folder: Path, targets: tuple[str, ...], architectures: tuple[str, ...] | None, output: Path) -> PrebuiltEnginePart:
        manifest = PluginManifest.load(folder)
        problem = manifest.contract_problem(ContractDescription.recorded_version(Repository.ENGINE / "contract"))
        if problem is not None:
            raise InvalidManifestError(problem, origin=manifest.origin)
        part = manifest.parts.get(PluginPart.ENGINE)
        if part is None or part.field("cmake") is None:
            raise InvalidManifestError(
                f'The plugin "{manifest.id}" has no engine part that builds from a CMake project, so it has nothing to package. Name the project in "parts.engine.cmake".', origin=manifest.origin
            )
        if output.resolve() == manifest.folder or manifest.folder in output.resolve().parents:
            raise InvalidOptionError(f'The option "--output" names `{Repository.shown(output)}`, which lies in the plugin. Name a folder outside it.')
        relative = str(part.field("cmake"))
        if "/" in relative.strip("/"):
            raise InvalidManifestError(
                f'The engine part of the plugin "{manifest.id}" names the folder `{relative}`, whose place the binaries take, so it lies at the root of the plugin. Move it there.',
                origin=manifest.origin,
            )
        binaries = self.binaries(manifest, output / relative)

        for target in targets:
            description = self.registry.target(target)
            if not part.names(description.platform) or not manifest.supports(description.platform):
                raise InvalidOptionError(f'The engine part of the plugin "{manifest.id}" does not apply to "{target}", whose platform is "{description.platform}".')
            backend = self.registry.entry(target)
            if Operation.PREBUILD not in backend.description.operations:
                raise InvalidOptionError(f'The backend "{backend.description.name}" of "{target}" builds no prebuilt engine parts.')
            request = PrebuildRequest(
                id=manifest.id,
                entries=manifest.engine_entries,
                plugin=manifest.folder,
                source=manifest.folder / relative,
                target=target,
                architectures=ReleaseSdks(self.context, self.registry).of(target, architectures),
                folder=Repository.BUILD / "plugins" / manifest.id / target,
                output=binaries.folder,
            )
            self.context.terminal.step(f'Building the engine part of the plugin "{manifest.id}" for "{target}"')
            built = backend.backend.prebuild(request)
            binaries = binaries.with_slices(tuple(PrebuiltEnginePart.Slice.of(library.target, library.kind, binaries.folder, library.file, library.import_library) for library in built))
            binaries.write()

        self.copy(manifest, relative, output)
        return binaries

    def binaries(self, manifest: PluginManifest, folder: Path) -> PrebuiltEnginePart:
        """The binaries already in the output that this run adds to, or a new empty set when the folder holds none or the binaries of another plugin version, contract version or set of entries, whose files it removes."""
        contract = ContractDescription.recorded_version(Repository.ENGINE / "contract")
        if (folder / PrebuiltEnginePart.FILE).is_file():
            known = PrebuiltEnginePart.load(folder)
            if (known.id, known.version, known.contract, known.entries) == (manifest.id, manifest.version, contract, manifest.engine_entries):
                return known
            self.context.terminal.note(
                f"The folder `{Repository.shown(folder)}` holds the binaries of version {known.version.text} of the plugin for version {known.contract} of the plugin contract, which this run replaces."
            )
        Folders.remove(folder)
        folder.mkdir(parents=True)
        return PrebuiltEnginePart(folder=folder.resolve(), contract=contract, id=manifest.id, version=manifest.version, entries=manifest.engine_entries, slices=())

    @staticmethod
    def copy(manifest: PluginManifest, relative: str, output: Path) -> None:
        """Copies the files of the plugin beside the binaries, without the source of the engine part, and writes its `plugin.json` with the engine part that names the binaries."""
        for path in sorted(manifest.folder.iterdir()):
            if path.name in (relative.strip("/"), PluginManifest.FILE) or AppPlugins.IGNORED(str(manifest.folder), [path.name]):
                continue
            destination = output / path.name
            if destination.is_dir():
                Folders.remove(destination)
            destination.unlink(missing_ok=True)
            if path.is_dir():
                shutil.copytree(path, destination, symlinks=True, ignore=AppPlugins.IGNORED)
            else:
                shutil.copy2(path, destination)

        document = json.loads((manifest.folder / PluginManifest.FILE).read_text(encoding="utf-8"))
        engine = {key: value for key, value in document["parts"][PluginPart.ENGINE].items() if key != "cmake"}
        document["parts"][PluginPart.ENGINE] = {"prebuilt": relative, **engine}
        (output / PluginManifest.FILE).write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")
