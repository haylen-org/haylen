import json
import struct
import sys
from pathlib import Path


class FakeBlender:
    """A program that answers as Blender does when the tooling runs its script: it prints its version, writes a GLB file whose name of a node is the text of the model, prints the files that the lines `names <file>` of the model name, records each run with its arguments and refuses a model that starts with `bad`."""

    PROGRAM = """
import json, pathlib, struct, sys

arguments = sys.argv[1:]
if "--version" in arguments:
    print("Blender 5.3.0")
    sys.exit()
command, *paths = arguments[arguments.index("--") + 1 :]
source, output = pathlib.Path(paths[0]), pathlib.Path(paths[1])
with open(pathlib.Path(sys.argv[0]).with_name("blender-runs.txt"), "a") as runs:
    runs.write(json.dumps([command, source.name, *paths[2:]]) + "\\n")
text = source.read_text(encoding="utf-8", errors="replace")
print("Read prefs")
if text.startswith("bad"):
    print("Error: The file holds no faces.")
    sys.exit(1)
for line in text.splitlines():
    if line.startswith("names "):
        file = source.parent / line.removeprefix("names ")
        print(f"{'Read' if file.is_file() else 'Missing'}: {file}")
document = json.dumps({"asset": {"version": "2.0"}, "nodes": [{"name": text}]}).encode()
document += b" " * (-len(document) % 4)
output.parent.mkdir(parents=True, exist_ok=True)
output.write_bytes(struct.pack("<4sIIII", b"glTF", 2, 20 + len(document), len(document), 0x4E4F534A) + document)
"""

    def __init__(self, folder: Path) -> None:
        self.path = folder / "blender"
        self.runs = folder / "blender-runs.txt"
        self.write("")

    def write(self, note: str) -> None:
        """Writes the program, whose note makes it another version of itself."""
        self.path.write_text(f"#!{sys.executable}\n{FakeBlender.PROGRAM}# {note}\n", encoding="utf-8")
        self.path.chmod(0o755)

    def taken(self) -> list[list[str]]:
        """The command, the model and the other arguments of each run since the last call."""
        text = self.runs.read_text(encoding="utf-8") if self.runs.exists() else ""
        self.runs.unlink(missing_ok=True)
        return [json.loads(line) for line in text.splitlines()]

    @staticmethod
    def glb(path: Path, document: dict[str, object], rest: bytes = b"") -> Path:
        """Writes a GLB file with a document of glTF and the chunks after it."""
        data = json.dumps(document).encode("utf-8")
        data += b" " * (-len(data) % 4)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(struct.pack("<4sIIII", b"glTF", 2, 20 + len(data) + len(rest), len(data), 0x4E4F534A) + data + rest)
        return path

    @staticmethod
    def document(glb: Path) -> dict[str, object]:
        """The document of glTF of a GLB file, whose lengths agree with the file."""
        data = glb.read_bytes()
        _, _, size, length, _ = struct.unpack_from("<4sIIII", data)
        assert size == len(data)
        return json.loads(data[20 : 20 + length])
