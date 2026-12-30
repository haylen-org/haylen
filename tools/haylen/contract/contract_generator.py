import hashlib
import json
import os
import re
import shutil
import tempfile
from dataclasses import dataclass
from pathlib import Path

from haylen.contract.c_header_writer import CHeaderWriter
from haylen.contract.contract_boundary import ContractBoundary
from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_rules import ContractRules
from haylen.contract.cpp_layer_writer import CppLayerWriter
from haylen.contract.fake_writer import FakeWriter
from haylen.contract.lua_client_writer import LuaClientWriter
from haylen.contract.lua_provider_writer import LuaProviderWriter
from haylen.contract.process_services_writer import ProcessServicesWriter
from haylen.contract.reference_writer import ReferenceWriter
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.outdated_contract_error import OutdatedContractError
from haylen.core.process import Process


class ContractGenerator:
    """Generates the C headers and the C++ layer of the plugin contract and its reference page from the description, or checks with `check` that the tree holds exactly what the description generates, that the description follows the rules of its entries, and that the version grew with every change of the description. The version stands in `contract.json` next to the number of fields that each struct had and the functions that each service and interface needed when it joined the contract, by which the rules know what joined it later. Every generated C and C++ file starts with a line that names its description and the digest of the rest of the file, so a test finds a file edited by hand without running the generator. The description of the tests of the engine in `engine/tests/data/contract` adds contexts to the contract of the engine, so its generator writes their layers into a folder of the tests and writes neither the version header nor the reference page."""

    STAMP = re.compile(r'^// The command "haylen engine contract" generates this file from `([^`]+)`, and the digest of the rest of the file is `([0-9a-f]{64})`\.$')

    # The bound of the run of "clang-format" on every generated file, which takes a few seconds.
    FORMAT_SECONDS = 600
    FORMAT_STYLE = ".clang-format"

    # The library whose public headers hold the layers of a context that names no `layer`.
    CORE = "core"

    @dataclass(frozen=True)
    class Paths:
        """Where the description, the hand-written headers of the boundary, the headers it generates, the version header, the names of the services of the process and the reference page lie, with the root that messages show paths from. The headers of each context go to the public headers of its library, the core in `engine/include` or the Lua layer in `engine/lua/include`, since the core never names Lua, the providers that Lua plugins give go to the public headers of the Lua layer in `scripted`, and the fakes of every service and interface go to the public headers of the test kit in `fakes`. A description of the tests writes every context into one folder and has no Lua providers, no fakes, no version header, no services of the process and no reference page of its own."""

        root: Path
        description: Path
        boundary: list[Path]
        include: Path
        layers: dict[str, Path]
        scripted: Path | None
        fakes: Path | None
        version: Path | None
        process: Path | None
        reference: Path | None

    def __init__(self, paths: ContractGenerator.Paths, clang_format: str) -> None:
        self.paths = paths
        self.clang_format = clang_format

    @staticmethod
    def repository(root: Path, clang_format: str) -> ContractGenerator:
        include = root / "engine" / "include"
        paths = ContractGenerator.Paths(
            root=root,
            description=root / "engine" / "contract",
            boundary=ContractBoundary.headers(include),
            include=include,
            layers={ContractGenerator.CORE: include, "lua": root / "engine" / "lua" / "include"},
            scripted=root / "engine" / "lua" / "include",
            fakes=root / "engine" / "test" / "include",
            version=include / CHeaderWriter.VERSION,
            process=include / ProcessServicesWriter.HEADER,
            reference=root / "docs" / "reference" / "contract.md",
        )
        return ContractGenerator(paths, clang_format)

    @staticmethod
    def tests(root: Path, clang_format: str) -> ContractGenerator:
        """The generator of the description of the tests of the engine, whose layers the engine tests include from `engine/tests/data/contract/include`."""
        folder = root / "engine" / "tests" / "data" / "contract"
        paths = ContractGenerator.Paths(
            root=root,
            description=folder / "description",
            boundary=ContractBoundary.headers(root / "engine" / "include"),
            include=folder / "include",
            layers={ContractGenerator.CORE: folder / "include", "lua": folder / "include"},
            scripted=None,
            fakes=None,
            version=None,
            process=None,
            reference=None,
        )
        return ContractGenerator(paths, clang_format)

    def shown(self, path: Path) -> str:
        return path.relative_to(self.paths.root).as_posix()

    def load(self) -> ContractDescription:
        description = ContractDescription.load(self.paths.description, self.shown(self.paths.description))
        problems = ContractRules(description).problems()
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The description of the plugin contract breaks these rules:\n{lines}", origin=self.shown(self.paths.description))
        return description

    def generate(self, process: Process) -> dict[str, object]:
        """Grows the version when the digest of the contract changed, writes every generated file and removes the generated files that the description no longer names."""
        description = self.load()
        digest = self.digest(description)
        fields = description.first_fields()
        functions = description.first_functions()
        if digest != description.recorded or fields != description.fields or functions != description.functions:
            description.version += digest != description.recorded
            description.recorded = digest
            description.fields = fields
            description.functions = functions
            record = {"version": description.version, "digest": digest, "fields": fields, "functions": functions}
            (self.paths.description / ContractDescription.VERSION_FILE).write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
        outputs = self.outputs(process, description)
        written = []
        for path, text in outputs.items():
            if not path.is_file() or path.read_text(encoding="utf-8") != text:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
                written.append(self.shown(path))
        removed = [self.shown(path) for path in self.generated_files() if path not in outputs]
        for name in removed:
            (self.paths.root / name).unlink()
        return {"version": description.version, "written": written, "removed": removed}

    def check(self, process: Process) -> dict[str, object]:
        description = self.load()
        problems = []
        recorded = (description.first_fields(), description.first_functions())
        if self.digest(description) != description.recorded or recorded != (description.fields, description.functions):
            problems.append(
                f'The description in `{self.shown(self.paths.description)}` or a header that engine parts compile in changed since version {description.version} of the contract. Run "haylen engine contract", which grows the version and generates the layers again.'
            )
        outputs = self.outputs(process, description)
        for path, text in outputs.items():
            if not path.is_file():
                problems.append(f'The file `{self.shown(path)}` is missing. Run "haylen engine contract" to generate it.')
            elif path.read_text(encoding="utf-8") != text:
                problems.append(f'The file `{self.shown(path)}` differs from what the description generates. Edit the description instead and run "haylen engine contract".')
        problems += [f'The file `{self.shown(path)}` comes from no entry of the description. Run "haylen engine contract" to remove it.' for path in self.generated_files() if path not in outputs]
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise OutdatedContractError(f"The plugin contract is not what its description generates:\n{lines}", origin=self.shown(self.paths.description))
        return {"version": description.version, "files": len(outputs)}

    def digest(self, description: ContractDescription) -> str:
        """The digest of the contract, which grows its version when it changes: the files of the description, the hand-written headers of the boundary, and the generated headers that engine parts compile in, as the writers give them before their format and their first line."""
        contents = {self.shown(path): path.read_bytes().replace(b"\r\n", b"\n") for path in [*description.files(), *self.paths.boundary]}
        contents |= {self.shown(path): text.encode("utf-8") for path, (_, text) in self.layer_sources(description).items()}
        digest = hashlib.sha256()
        for name, content in contents.items():
            digest.update(name.encode("utf-8") + b"\0" + content + b"\0")
        return digest.hexdigest()

    def layer_sources(self, description: ContractDescription) -> dict[Path, tuple[str, str]]:
        """The C header and the C++ layer of every context, each file with the file of the description that it comes from and its text."""
        c_header = CHeaderWriter(description)
        cpp_layer = CppLayerWriter(description)
        sources: dict[Path, tuple[str, str]] = {}
        for file, document in description.contexts:
            source = f"{self.shown(self.paths.description)}/{file}"
            include = self.paths.layers[document.get("layer", ContractGenerator.CORE)]
            sources[include / CHeaderWriter.FOLDER / ContractNames.c_header(document["context"])] = (source, c_header.header(document))
            for relative, text in cpp_layer.files(document).items():
                sources[include / relative] = (source, text)
        return sources

    def outputs(self, process: Process, description: ContractDescription) -> dict[Path, str]:
        """Every generated file with its content."""
        sources = self.layer_sources(description)
        if self.paths.version is not None:
            version_source = f"{self.shown(self.paths.description)}/{ContractDescription.VERSION_FILE}"
            sources[self.paths.version] = (version_source, CHeaderWriter(description).version_header())
        if self.paths.process is not None:
            sources[self.paths.process] = (self.shown(self.paths.description), ProcessServicesWriter(description).header())
        if self.paths.fakes is not None:
            fakes = FakeWriter(description)
            for file, document in description.contexts:
                for relative, text in fakes.files(document).items():
                    sources[self.paths.fakes / relative] = (f"{self.shown(self.paths.description)}/{file}", text)
        if self.paths.scripted is not None:
            scripted = LuaProviderWriter(description).files() | LuaClientWriter(description).files()
            for relative, text in scripted.items():
                sources[self.paths.scripted / relative] = (self.shown(self.paths.description), text)
        formatted = self.formatted(process, {path: text for path, (_, text) in sources.items()})
        outputs = {path: self.stamped(source, formatted[path]) for path, (source, _) in sources.items()}
        if self.paths.reference is not None:
            outputs[self.paths.reference] = ReferenceWriter(description).page()
        return outputs

    def formatted(self, process: Process, texts: dict[Path, str]) -> dict[Path, str]:
        """Formats the generated files as `clang-format` formats the files at their paths, in one run over a copy of them in a folder of its own that mirrors the root, since each run of the tool takes longer to start than to format a file."""
        with tempfile.TemporaryDirectory() as folder:
            mirror = Path(folder)
            style = self.paths.root / ContractGenerator.FORMAT_STYLE
            if style.is_file():
                shutil.copyfile(style, mirror / ContractGenerator.FORMAT_STYLE)

            copies = {path: mirror / path.relative_to(self.paths.root) for path in texts}
            for path, copy in copies.items():
                copy.parent.mkdir(parents=True, exist_ok=True)
                copy.write_text(texts[path], encoding="utf-8", newline="\n")

            listed = mirror / "files.txt"
            listed.write_text("\n".join(str(copy) for copy in copies.values()), encoding="utf-8")
            finished = process.attempt([self.clang_format, "--style=file", "-i", f"--files={listed}"], cwd=mirror, seconds=ContractGenerator.FORMAT_SECONDS)
            if finished.code != 0:
                reason = finished.error_text.replace(f"{mirror}{os.sep}", "").strip()
                raise OutdatedContractError(f'The command "clang-format" could not format the generated files: {reason}', origin=self.shown(self.paths.description))
            return {path: copy.read_text(encoding="utf-8") for path, copy in copies.items()}

    @staticmethod
    def stamped(source: str, text: str) -> str:
        digest = hashlib.sha256(text.encode("utf-8")).hexdigest()
        return f'// The command "haylen engine contract" generates this file from `{source}`, and the digest of the rest of the file is `{digest}`.\n{text}'

    def generated_files(self) -> list[Path]:
        """The files under the public headers of every library and of the test kit that start with the line of a generated file."""
        folders = set(self.paths.layers.values()) | ({self.paths.fakes} if self.paths.fakes is not None else set())
        found = []
        for path in sorted({path for include in folders for path in include.rglob("*")}):
            if path.suffix in (".h", ".hpp") and path.is_file():
                with path.open(encoding="utf-8") as file:
                    first = file.readline().rstrip("\n")
                if ContractGenerator.STAMP.match(first):
                    found.append(path)
        return found

    @staticmethod
    def edited_by_hand(path: Path) -> bool:
        """Whether a generated file differs from the digest that its first line records, which only an edit by hand makes."""
        first, _, rest = path.read_text(encoding="utf-8").partition("\n")
        stamp = ContractGenerator.STAMP.match(first)
        return stamp is None or hashlib.sha256(rest.encode("utf-8")).hexdigest() != stamp.group(2)
