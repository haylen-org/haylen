from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository


class WasmReader:
    """The bytes of a WebAssembly file, or of a section of it, with the place that the reading reached."""

    # How every WebAssembly file starts, with the version of its format.
    MAGIC = b"\0asm\1\0\0\0"
    # The kinds of what a module imports and exports by their number in the format.
    FUNCTION, TABLE, MEMORY, GLOBAL, TAG = range(5)
    # The bit of the limits of a table or a memory that says that a maximum follows.
    HAS_MAXIMUM = 1

    def __init__(self, path: Path, data: bytes) -> None:
        self.path = path
        self.data = data
        self.place = 0

    @staticmethod
    def open(path: Path) -> WasmReader:
        """Opens a file at its first section."""
        reader = WasmReader(path, path.read_bytes())
        if reader.take(len(WasmReader.MAGIC)) != WasmReader.MAGIC:
            raise reader.refuse()
        return reader

    def refuse(self) -> BuildError:
        return BuildError(f"The file `{Repository.shown(self.path)}` is not a WebAssembly file that the tooling can read. Build it again.")

    @property
    def ended(self) -> bool:
        return self.place >= len(self.data)

    def take(self, size: int) -> bytes:
        if self.place + size > len(self.data):
            raise self.refuse()
        self.place += size
        return self.data[self.place - size : self.place]

    def rest(self) -> bytes:
        return self.take(len(self.data) - self.place)

    def number(self) -> int:
        """A number in the variable length of the format, seven bits in each byte."""
        value = 0
        shift = 0
        while True:
            byte = self.take(1)[0]
            value |= (byte & 0x7F) << shift
            shift += 7
            if byte < 0x80:
                return value

    def name(self) -> str:
        return self.take(self.number()).decode("utf-8", "replace")

    def part(self) -> tuple[int, WasmReader]:
        """The next section, or the next part of a section, by its number, with its bytes."""
        identifier = self.take(1)[0]
        return identifier, WasmReader(self.path, self.take(self.number()))

    def skip_limits(self) -> None:
        limits = self.number()
        self.number()
        if limits & WasmReader.HAS_MAXIMUM:
            self.number()

    def skip_type(self) -> None:
        """Skips the kind of an import and what the import says about itself."""
        kind = self.take(1)[0]
        if kind == WasmReader.FUNCTION:
            self.number()
        elif kind == WasmReader.TABLE:
            self.take(1)
            self.skip_limits()
        elif kind == WasmReader.MEMORY:
            self.skip_limits()
        elif kind in (WasmReader.GLOBAL, WasmReader.TAG):
            self.take(1)
            self.number()
        else:
            raise self.refuse()
