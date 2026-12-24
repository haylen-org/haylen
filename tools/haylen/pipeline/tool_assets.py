import hashlib
import json
from collections.abc import Mapping, Sequence
from pathlib import Path, PurePosixPath

from haylen.core.errors.build_error import BuildError
from haylen.core.file_stamps import FileStamps
from haylen.core.folders import Folders
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.tool_extension import ToolExtension
from haylen.extensions.tool_tasks import ToolTasks
from haylen.model.package_layout import PackageLayout
from haylen.model.resolved_product import ResolvedProduct
from haylen.pipeline.product_inputs import ProductInputs


class ToolAssets:
    """Runs the importers, compilers and asset processors of the tool extensions of the plugins of a product on the files of the app and its plugins that their suffixes name, and keeps what they write in the folder `processed` of the product by package path, which the package carries in place of the files. The first extension in the order of the plugins that takes a suffix converts its files, and an importer or a compiler comes before an asset processor. A file runs again only when it, its extension or the target changed, or when what it wrote is gone, so a preparation of the same inputs runs no task."""

    # The record of what the extensions wrote for each file, next to the folder `processed` of the product.
    RECORD = "haylen-extensions.json"
    CONVERTERS = ("importer", "compiler")
    # The inputs that the record names for results whose source changed while they were made, which no file has.
    UNKNOWN = ""

    def __init__(self, context: ToolingContext, product: ResolvedProduct) -> None:
        self.context = context
        self.product = product
        primary = product.primary
        self.extensions = [(extension, kind) for kind in (*ToolAssets.CONVERTERS, "assetProcessor") for extension in ToolExtension.of(primary.plugins, primary.contributions, kind)]
        self.tasks = ToolTasks(context)

    def taker(self, path: str) -> tuple[ToolExtension, str] | None:
        return next(((extension, kind) for extension, kind in self.extensions if extension.takes(path)), None)

    def source_stamp(self, layout: PackageLayout) -> str:
        """The stamp of every file that an extension takes, which changes when such a file is saved."""
        return FileStamps.digest({name: path for name, path in layout.sources().items() if self.taker(name) is not None})

    def extension_digest(self, extension: ToolExtension) -> str:
        """Hashes what decides what an extension writes: its contribution, the version and the values of its plugin, the code that runs it and the target and configuration of the product."""
        hashed = hashlib.sha256()
        described = [
            extension.name,
            extension.kinds,
            extension.files,
            extension.plugin.manifest.version.text,
            Frozen.thaw(extension.plugin.parameters),
            self.product.target_name,
            self.product.configuration.value,
        ]
        hashed.update(json.dumps(described, sort_keys=True, default=str).encode())
        code = extension.plugin.folder / ToolExtension.TOOLING if extension.python is not None else Path(extension.command()[0])
        for name, path in sorted(ProductInputs.folder("code", code).items()):
            hashed.update(name.encode() + b"\0" + path.read_bytes())
        return hashed.hexdigest()

    def update(self, layout: PackageLayout) -> list[str]:
        """Runs the extensions on the files whose results are out of date, removes the results of files that are gone, and returns the package paths of the files that ran."""
        processed = layout.processed
        # The folder may hold what the extensions of a plugin wrote that the app no longer lists, which leaves the package too.
        if processed is None or not (self.extensions or processed.is_dir()):
            return []
        record_file = processed.parent / ToolAssets.RECORD
        record = ToolAssets.read_record(record_file)
        digests = {extension.name: self.extension_digest(extension) for extension, _ in self.extensions}
        sources = layout.sources()
        kept: dict[str, dict[str, object]] = {}
        waiting = dict(record)
        ran = []
        try:
            for path, source in sources.items():
                waiting.pop(path, None)
                taken = self.taker(path)
                if taken is None:
                    continue
                extension, kind = taken
                saved = FileStamps.digest({path: source})
                inputs = hashlib.sha256(f"{digests[extension.name]}:{ToolAssets.file_digest(source)}".encode()).hexdigest()
                entry = record.get(path)
                if entry is None or entry["inputs"] != inputs or not all((processed / output).is_file() for output in entry["outputs"]):
                    outputs = self.convert(extension, kind, path, source, processed)
                    # A file that was saved while the extension read it may not be the one that the results hold, so it runs again.
                    unchanged = FileStamps.digest({path: source}) == saved
                    entry = {"inputs": inputs if unchanged else ToolAssets.UNKNOWN, "outputs": outputs}
                    ran.append(path)
                ToolAssets.check_outputs(path, entry["outputs"], sources, kept)
                kept[path] = entry
        except BaseException:
            # The files that ran before the one that failed hold their new results, which their entries of the record must not call the old ones.
            ToolAssets.save_record(record_file, record, waiting | kept)
            raise

        Folders.keep_only(processed, {output for entry in kept.values() for output in entry["outputs"]})
        ToolAssets.save_record(record_file, record, kept)
        return ran

    def convert(self, extension: ToolExtension, kind: str, path: str, source: Path, processed: Path) -> list[str]:
        """Runs the task of one file, which writes into a folder of its own, puts what it wrote into the folder `processed` and returns its package paths. What it wrote must lie in the folder that it received."""
        converts = kind in ToolAssets.CONVERTERS
        folder = PurePosixPath(path).parent
        with StagedFiles.folder(processed) as staged:
            place = staged / folder
            place.mkdir(parents=True)
            output = place if converts else staged / path
            request = {"source": str(source), "path": path, "output": str(output)}
            result = self.tasks.run(extension, kind, request, app=self.product.app, target=self.product.target_name, configuration=self.product.configuration)
            written = [(folder / name).as_posix() for name in result["files"]] if converts else [path]
            missing = [name for name in written if not (staged / name).is_file() or not (staged / name).resolve().is_relative_to(place.resolve())]
            if missing:
                raise BuildError(f"{extension.title} wrote no file {', '.join(f'"{name}"' for name in missing)} for `{Repository.shown(source)}` where it was asked to. Fix the extension.")
            for name in written:
                StagedFiles.place(staged / name, processed / name)
        self.context.terminal.success(f'Converted `{Repository.shown(source)}` with the {kind} "{extension.name}".')
        return written

    @staticmethod
    def check_outputs(path: str, outputs: Sequence[str], sources: Mapping[str, Path], kept: dict[str, dict[str, object]]) -> None:
        """Fails when what a file converts into takes the place of another file of the package, a file of the app or a plugin or a result of another file, whose entry then leaves `kept`, so it runs again once one of them has another name."""
        for output in outputs:
            other = next((name for name, entry in kept.items() if output in entry["outputs"]), None)
            if other is not None:
                del kept[other]
                raise BuildError(f"The files `{other}` and `{path}` both convert into `{output}`, and the package holds one file of that path. Rename one of them.")
            if output in sources and output != path:
                raise BuildError(
                    f"The file `{path}` converts into `{output}`, which the app or a plugin holds as a file of its own. Rename one of them, or remove the file that the conversion writes."
                )

    @staticmethod
    def save_record(record_file: Path, record: Mapping[str, object], entries: Mapping[str, object]) -> None:
        if entries != record:
            StagedFiles.write(record_file, json.dumps(entries, indent=2, sort_keys=True) + "\n")

    @staticmethod
    def file_digest(path: Path) -> str:
        with path.open("rb") as file:
            return hashlib.file_digest(file, "sha256").hexdigest()

    @staticmethod
    def read_record(record_file: Path) -> dict[str, dict[str, object]]:
        """The record of the files that extensions converted for the product, empty when none ran here yet or the record is damaged, so every file runs again."""
        try:
            return json.loads(record_file.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return {}
