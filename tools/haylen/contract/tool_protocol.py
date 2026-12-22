import json
from collections.abc import Mapping
from functools import cache
from pathlib import Path
from typing import Any

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator


class ToolProtocol:
    """The protocol of tool extensions that `engine/contract/tooling.json` describes: the messages that the tooling and an extension write each other, one JSON object per line, and the kinds of tasks, each with the schema of its request and of its result. The description belongs to the plugin contract, so a change of it grows the version of the contract."""

    FILE = "tooling.json"

    def __init__(self, document: Mapping[str, Any]) -> None:
        self.document = document
        self.messages = {message["name"]: message for message in document["messages"]}
        self.kinds = {kind["name"]: kind for kind in document["kinds"]}
        self.validators: dict[tuple[str, str], SchemaValidator] = {}

    @staticmethod
    def load(folder: Path, shown: str) -> ToolProtocol:
        """Reads and checks the description in the folder of the contract, which `shown` names in messages."""
        path = folder / ToolProtocol.FILE
        try:
            document = json.loads(path.read_text(encoding="utf-8"))
        except FileNotFoundError:
            raise InvalidManifestError(f"The file `{shown}/{ToolProtocol.FILE}` is missing. Write the description of the protocol of tool extensions there.", origin=shown) from None
        except json.JSONDecodeError as error:
            raise InvalidManifestError(f"The file `{shown}/{ToolProtocol.FILE}` is not valid JSON at line {error.lineno}, column {error.colno}: {error.msg}.", origin=shown) from None
        SchemaValidator.of("tooling.schema.json").require(document, f"{shown}/{ToolProtocol.FILE}")
        protocol = ToolProtocol(document)
        unknown = [kind["name"] for kind in document["kinds"] if "sameAs" in kind and "request" not in protocol.kinds.get(kind["sameAs"], {})]
        if unknown:
            raise InvalidManifestError(f"The kinds {SchemaValidator.choices(unknown, 'and')} of `{shown}/{ToolProtocol.FILE}` take the request of a kind that describes none.", origin=shown)
        return protocol

    @staticmethod
    @cache
    def engine() -> ToolProtocol:
        """The protocol of the engine of this repository."""
        folder = Repository.ENGINE / "contract"
        return ToolProtocol.load(folder, Repository.shown(folder))

    def kind(self, name: str) -> Mapping[str, Any]:
        """The kind with its request and result, which a kind that takes those of another kind reads from it."""
        kind = self.kinds[name]
        return self.kinds[kind["sameAs"]] if "sameAs" in kind else kind

    def validator(self, part: str, name: str) -> SchemaValidator:
        """The validator of a message by its name with the part `message`, or of the request or the result of a kind with the part `request` or `result`, made once."""
        key = (part, name)
        if key not in self.validators:
            schema = self.messages[name]["schema"] if part == "message" else self.kind(name)[part]
            self.validators[key] = SchemaValidator(schema)
        return self.validators[key]
