import json
import re
from pathlib import Path
from typing import Any, ClassVar

from haylen.contract.contract_entry import ContractEntry
from haylen.contract.contract_type import ContractType
from haylen.contract.tool_protocol import ToolProtocol
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator


class ContractDescription:
    """The description of the plugin contract: the JSON file of each context in a folder, checked against `contract.schema.json`, the protocol of tool extensions in `tooling.json` where the folder holds one, the version and digest that `contract.json` records, and every entry by its qualified name."""

    VERSION_FILE = "contract.json"
    # The names of the functions that register something, by the words of `docs/tools/api-policy.md`.
    REGISTERING = re.compile(r"add([A-Z0-9]\w*)?|listen|replace")
    # The kinds of a value that carries the owner of a registration.
    OWNERS: ClassVar[frozenset[str]] = frozenset({"owner"})

    def __init__(self, folder: Path, contexts: list[tuple[str, dict[str, Any]]], tooling: ToolProtocol | None, version: int, recorded: str) -> None:
        self.folder = folder
        self.contexts = contexts
        self.tooling = tooling
        self.version = version
        self.recorded = recorded
        self.entries: dict[str, ContractEntry] = {}
        for file, document in contexts:
            self.index(file, document)

    @staticmethod
    def load(folder: Path, shown: str) -> ContractDescription:
        """Reads and checks the description in `folder`, which `shown` names in messages."""
        contexts: list[tuple[str, dict[str, Any]]] = []
        for path in sorted(folder.glob("*.json")):
            if path.name in (ContractDescription.VERSION_FILE, ToolProtocol.FILE):
                continue
            document = ContractDescription.read(path, f"{shown}/{path.name}")
            SchemaValidator.of("contract.schema.json").require(document, f"{shown}/{path.name}")
            contexts.append((path.name, document))
        tooling = ToolProtocol.load(folder, shown) if (folder / ToolProtocol.FILE).is_file() else None
        record = ContractDescription.record(folder, shown)
        return ContractDescription(folder, contexts, tooling, record["version"], record["digest"])

    @staticmethod
    def record(folder: Path, shown: str) -> Any:
        """The version and the digest that `contract.json` of the description in `folder` records."""
        record = ContractDescription.read(folder / ContractDescription.VERSION_FILE, f"{shown}/{ContractDescription.VERSION_FILE}")
        SchemaValidator.of("contract-version.schema.json").require(record, f"{shown}/{ContractDescription.VERSION_FILE}")
        return record

    @staticmethod
    def recorded_version(folder: Path) -> int:
        """The version of the plugin contract that `contract.json` records, which a plugin names as the oldest version it was written for."""
        return ContractDescription.record(folder, Repository.shown(folder))["version"]

    @staticmethod
    def read(path: Path, shown: str) -> Any:
        if not path.is_file():
            raise InvalidManifestError(f'The file `{shown}` is missing. Write it, or run "haylen engine contract" to write the version and digest of the contract.', origin=shown)
        try:
            return json.loads(path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as error:
            raise InvalidManifestError(f"The file `{shown}` is not valid JSON at line {error.lineno}, column {error.colno}: {error.msg}.", origin=shown) from error

    def files(self) -> list[Path]:
        """Every file of the description besides the one of its version."""
        return [path for path in sorted(self.folder.glob("*.json")) if path.name != ContractDescription.VERSION_FILE]

    def index(self, file: str, document: dict[str, Any]) -> None:
        context = document["context"]
        self.add(ContractEntry("context", context, None, context, document, file))
        for category, key in (("enum", "enums"), ("struct", "structs")):
            for item in document.get(key, []):
                self.add(ContractEntry(category, context, None, item["name"], item, file))
        for category, key in (("interface", "interfaces"), ("service", "services")):
            for holder in document.get(key, []):
                self.add(ContractEntry(category, context, None, holder["name"], holder, file))
                for nested_category, nested_key in (("enum", "enums"), ("struct", "structs"), ("event", "events")):
                    for item in holder.get(nested_key, []):
                        self.add(ContractEntry(nested_category, context, holder["name"], item["name"], item, file))

    def add(self, entry: ContractEntry) -> None:
        key = entry.qualified()
        existing = self.entries.get(key)
        if existing is not None:
            raise InvalidManifestError(f"The files `{existing.file}` and `{entry.file}` both describe `{key}`. Give one of them another name.", origin=entry.file)
        self.entries[key] = entry

    def resolve(self, context: str, owner: str | None, name: str) -> ContractEntry | None:
        """Finds the entry that a type names from inside a service or interface of a context: a type of the same holder, of the context, of another holder of the context such as `Log.Record`, or of another context such as `core.Log.Record`."""
        candidates = []
        if owner:
            candidates.append(f"haylen.{context}.{owner}.{name}")
        candidates += [f"haylen.{context}.{name}", f"haylen.{name}"]
        for candidate in candidates:
            entry = self.entries.get(candidate)
            if entry is not None and entry.category != "context":
                return entry
        return None

    def holders(self, document: dict[str, Any]) -> list[tuple[str, dict[str, Any]]]:
        """The interfaces and services of a context, each with its category."""
        return [("interface", item) for item in document.get("interfaces", [])] + [("service", item) for item in document.get("services", [])]

    def types_of(self, document: dict[str, Any]) -> list[tuple[ContractType | None, str, str | None, str]]:
        """Every type that a context writes, with its text, the holder it is written in and the place it is written at, such as `the parameter "index" of the function "Plugins.describe"`."""
        found: list[tuple[ContractType | None, str, str | None, str]] = []
        for _, holder in self.holders(document):
            name = holder["name"]
            for key, word in (("structs", "struct"), ("events", "event")):
                for struct in holder.get(key, []):
                    for field in struct["fields"]:
                        found.append((ContractType.parse(field["type"]), field["type"], name, f'the field "{field["name"]}" of the {word} "{name}.{struct["name"]}"'))
            for function in holder.get("functions", []):
                place = f'the function "{name}.{function["name"]}"'
                for parameter in function["parameters"]:
                    found.append((ContractType.parse(parameter["type"]), parameter["type"], name, f'the parameter "{parameter["name"]}" of {place}'))
                if "returns" in function:
                    found.append((ContractType.parse(function["returns"]["type"]), function["returns"]["type"], name, f"the result of {place}"))
        for struct in document.get("structs", []):
            for field in struct["fields"]:
                found.append((ContractType.parse(field["type"]), field["type"], None, f'the field "{field["name"]}" of "{struct["name"]}"'))
        return found

    def events(self) -> list[ContractEntry]:
        """Every event of the description, each nested in the service that publishes it."""
        return [entry for entry in self.entries.values() if entry.category == "event"]

    def required_objects(self, context: str, owner: str | None, value: dict[str, Any], lists: bool = False) -> list[str]:
        """The objects that a value, such as the return of a function, holds and that the description does not mark as ones that may be missing, each by the path of its field through the structs of the value, which is empty for the value itself, and with `lists` through the items of its lists too."""
        parsed = ContractType.parse(value["type"])
        while lists and parsed is not None and parsed.kind == "list":
            parsed = parsed.item
        if parsed is None or parsed.kind not in ("object", "struct"):
            return []
        if parsed.kind == "object":
            return [] if value.get("optional") else [""]
        entry = self.resolve(context, owner, parsed.argument or "")
        if entry is None:
            return []
        return [f"{field['name']}.{path}" if path else field["name"] for field in entry.data["fields"] for path in self.required_objects(entry.context, entry.owner, field, lists)]

    def registers(self, context: str, owner: str, function: dict[str, Any]) -> bool:
        """Whether a function has the name and the owner of a registration, such as `add` and `listen`. The owner in the options of a `replace`, such as the one of `Scenes`, ends only the answer of the call."""
        if ContractDescription.REGISTERING.fullmatch(function["name"]) is None:
            return False
        if function["name"] == "replace":
            return any(parameter["type"] == "owner" for parameter in function["parameters"])
        return any(self.holds(context, owner, ContractType.parse(parameter["type"]), ContractDescription.OWNERS) for parameter in function["parameters"])

    def holds(self, context: str, owner: str | None, parsed: ContractType | None, kinds: frozenset[str]) -> bool:
        """Whether a value of a type holds a value of one of the kinds, directly, in a list or in a field of a struct, such as a variant, whose conversion to C++ may fail."""
        if parsed is None:
            return False
        if parsed.kind in kinds:
            return True
        if parsed.kind == "list":
            return self.holds(context, owner, parsed.item, kinds)
        if parsed.kind != "struct":
            return False
        entry = self.resolve(context, owner, parsed.argument or "")
        if entry is None:
            return False
        return any(self.holds(entry.context, entry.owner, ContractType.parse(field["type"]), kinds) for field in entry.data["fields"])
