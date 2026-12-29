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
    """The description of the plugin contract: the JSON file of each context in a folder, checked against `contract.schema.json`, the protocol of tool extensions in `tooling.json` where the folder holds one, the version, the digest, the first number of fields of each struct and the first functions of each service and interface that `contract.json` records, and every entry by its qualified name."""

    VERSION_FILE = "contract.json"
    # The names of the functions that register something, by the words of `docs/tools/api-policy.md`.
    REGISTERING = re.compile(r"add([A-Z0-9]\w*)?|listen|replace")
    # The kinds of a value that carries the owner of a registration.
    OWNERS: ClassVar[frozenset[str]] = frozenset({"owner"})

    def __init__(
        self, folder: Path, contexts: list[tuple[str, dict[str, Any]]], tooling: ToolProtocol | None, version: int, recorded: str, fields: dict[str, int], functions: dict[str, list[str]]
    ) -> None:
        self.folder = folder
        self.contexts = contexts
        self.tooling = tooling
        self.version = version
        self.recorded = recorded
        self.fields = fields
        self.functions = functions
        self.entries: dict[str, ContractEntry] = {}
        for file, document in contexts:
            self.index(file, document)
        for _, document in contexts:
            self.mark_capabilities(document)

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
        return ContractDescription(folder, contexts, tooling, record["version"], record["digest"], record["fields"], record["functions"])

    @staticmethod
    def record(folder: Path, shown: str) -> Any:
        """The version, the digest, the numbers of fields and the functions that `contract.json` of the description in `folder` records."""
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

    def first_fields(self) -> dict[str, int]:
        """The number of fields of each struct when it joined the contract, by its qualified name: the recorded one, the one it has now for a struct that no record names, and the lower one for a struct that lost fields."""
        found = {}
        for name, entry in sorted(self.entries.items()):
            if entry.category == "struct":
                count = len(entry.data["fields"])
                found[name] = min(self.fields.get(name, count), count)
        return found

    def first_functions(self) -> dict[str, list[str]]:
        """The functions that every provider of each service and interface gave when it joined the contract, by its qualified name: the recorded ones, or the ones it needs now for one that no record names."""
        found = {}
        for name, entry in sorted(self.entries.items()):
            if entry.category in ("service", "interface"):
                needed = [function["name"] for function in entry.data.get("functions", []) if "optional" not in function]
                found[name] = self.functions.get(name, needed)
        return found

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

    def capabilities_of(self, context: str, holder: dict[str, Any]) -> list[dict[str, Any]]:
        """The capabilities that the functions of an interface belong to, each a field of the struct that its key `capabilities` names, or none for an interface without the key."""
        entry = self.resolve(context, holder["name"], holder["capabilities"]) if "capabilities" in holder else None
        return entry.data["fields"] if entry is not None else []

    @staticmethod
    def capabilities_named(function: dict[str, Any]) -> list[str]:
        """The capabilities of a function, which a provider gives once its backend names one of them."""
        named = function.get("capability", [])
        return [named] if isinstance(named, str) else named

    def mark_capabilities(self, document: dict[str, Any]) -> None:
        """Marks every function of a capability as one that a provider may leave out. A call of one that can fail with `unsupported` says what the backend lacks, and the others, which only work on what the capability made, answer that there is nothing."""
        context = document["context"]
        for holder in document.get("interfaces", []):
            lacking = {field["name"]: field.get("lacks", "") for field in self.capabilities_of(context, holder)}
            for function in holder["functions"]:
                named = self.capabilities_named(function)
                if not named or "optional" in function or any(name not in lacking for name in named):
                    continue
                if "unsupported" in function.get("errors", []):
                    function["optional"] = {"fails": f"The backend {lacking[named[0]]}."}
                else:
                    function["optional"] = {"answers": self.nothing(context, holder["name"], function), "documentation": f"The backend {lacking[named[0]]}, so there is nothing to answer."}

    def nothing(self, context: str, owner: str, function: dict[str, Any]) -> bool | int | str | None:
        """The answer of a function that has nothing to answer, by the kind of what it returns."""
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        if returned is None:
            return None
        if returned.kind == "bool":
            return False
        if returned.kind == "enum":
            entry = self.resolve(context, owner, returned.argument or "")
            return entry.data["values"][0]["name"] if entry is not None else None
        return 0 if returned.kind in ("i32", "u32", "i64", "u64", "f32", "f64") else None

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

    def referenced_contexts(self, document: dict[str, Any]) -> list[str]:
        """The other contexts whose enums, structs and interfaces the entries of a context take, whose C headers its own includes."""
        context = document["context"]
        found = set()
        for parsed, _, holder, _ in self.types_of(document):
            named = parsed.item if parsed is not None and parsed.item is not None else parsed
            if named is None or named.argument is None or named.kind == "handle":
                continue
            entry = self.resolve(context, holder, named.argument)
            if entry is not None and entry.context != context:
                found.add(entry.context)
        return sorted(found)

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
