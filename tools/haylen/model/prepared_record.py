import json
from collections.abc import Mapping
from pathlib import Path


class PreparedRecord:
    """The record of the assets that the model tool prepared for the packages of a platform, beside their folder, by the package path of each asset: the digest of the inputs, the package path of every file that the preparation wrote with its digest, and the package paths of the files that the package no longer takes, such as the buffer of a `.gltf` file whose prepared form has a buffer of its own."""

    @staticmethod
    def file(prepared: Path) -> Path:
        """The record of a folder of prepared assets."""
        return prepared.with_name(f"{prepared.name}.json")

    @staticmethod
    def read(record_file: Path) -> dict[str, dict[str, object]]:
        """The record of a platform, empty when nothing was prepared for it yet or the record is damaged, so every asset runs again."""
        try:
            return json.loads(record_file.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return {}

    @staticmethod
    def write(record_file: Path, record: Mapping[str, Mapping[str, object]]) -> None:
        record_file.parent.mkdir(parents=True, exist_ok=True)
        record_file.write_text(json.dumps(record, indent=2, sort_keys=True) + "\n", encoding="utf-8")
