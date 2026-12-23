import json
from collections.abc import Mapping
from pathlib import Path

from haylen.core.staged_files import StagedFiles


class PreparedRecord:
    """The record of the assets that a step made for packages, those that the model tool prepared for a platform or the models that Blender converted, beside the folder of its results, by the package path of each asset: the digest of the inputs, the package path of every file that the preparation wrote with its digest, and the package paths of the files that the package no longer takes, such as the buffer of a `.gltf` file whose prepared form has a buffer of its own. The entry of a converted model also holds the files that it reads beside itself, `reads`, with their digests."""

    @staticmethod
    def file(prepared: Path) -> Path:
        """The record of a folder of results."""
        return prepared.with_name(f"{prepared.name}.json")

    @staticmethod
    def read(record_file: Path) -> dict[str, dict[str, object]]:
        """The record of a folder, empty when nothing was made for it yet or the record is damaged, so every asset runs again."""
        try:
            return json.loads(record_file.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return {}

    @staticmethod
    def write(record_file: Path, record: Mapping[str, Mapping[str, object]]) -> None:
        StagedFiles.write(record_file, json.dumps(record, indent=2, sort_keys=True) + "\n")
