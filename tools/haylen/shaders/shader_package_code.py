import struct
from compression import zstd
from typing import ClassVar

from haylen.core.errors.build_error import BuildError


class ShaderPackageCode:
    """Where the code of each shader language lies in a shader package of the compiler. A package holds a header, its compressed index and the chunks with its code, each with the code of one language, some of which need a dictionary of their language. It reads the index only as far as the list of the sources, which names the language and the chunk of every stage. The engine and the content tool read the same format in C++, and this reader stands beside them because the web SDK also builds on machines that hold no content tool. A test holds its version to the one of the engine."""

    MAGIC = b"haylensh"
    VERSION = 18
    HEADER = struct.Struct("<8s3I")
    # The number of each language in a package.
    LANGUAGES: ClassVar[dict[str, int]] = {
        "msl-macos": 0,
        "msl-ios": 1,
        "msl-ios-simulator": 2,
        "hlsl5": 3,
        "dxil": 4,
        "glsl430": 5,
        "glsl300es": 6,
        "glsl310es": 7,
        "wgsl": 8,
        "spirv": 9,
        "port": 10,
    }
    # The mark of a property that has a range, whose two numbers follow it.
    RANGE = 2

    def __init__(self, name: str, package: bytes) -> None:
        self.name = name
        self.package = package
        self.index = b""
        self.position = 0
        self.dictionaries: list[tuple[int, int]] = []
        self.chunks: list[tuple[int, int, int]] = []
        self.sources: list[tuple[int, int]] = []
        try:
            self.head = self.read_index()
        except (struct.error, zstd.ZstdError, IndexError, UnicodeDecodeError) as error:
            raise self.damaged() from error

    def damaged(self) -> BuildError:
        return BuildError(f'The shader package "{self.name}" of the engine build is damaged. Build the SDK again with "haylen sdk build --target web".')

    @property
    def languages(self) -> tuple[str, ...]:
        """The names of the languages that the package holds code of, in the order of the package format."""
        held = {target for target, _ in self.sources}
        return tuple(name for name, number in ShaderPackageCode.LANGUAGES.items() if number in held)

    def ranges(self, language: str) -> list[tuple[int, int]]:
        """The ranges of the package that hold the code of the language with the dictionaries that it needs, each with its start and its size, in their order and joined where they touch."""
        number = ShaderPackageCode.LANGUAGES[language]
        chunks = {self.chunks[chunk] for target, chunk in self.sources if target == number}
        # A chunk names its dictionary by its place from 1, and 0 stands for none.
        parts = {(offset, size) for offset, size, _ in chunks} | {self.dictionaries[dictionary - 1] for _, _, dictionary in chunks if dictionary > 0}
        joined: list[tuple[int, int]] = []
        for offset, size in sorted(parts):
            start = self.head + offset
            if joined and sum(joined[-1]) == start:
                joined[-1] = (joined[-1][0], joined[-1][1] + size)
            else:
                joined.append((start, size))
        return joined

    def read_index(self) -> int:
        """Reads the index and returns the size of the header and the index together."""
        magic, version, packed, length = ShaderPackageCode.HEADER.unpack_from(self.package)
        head = ShaderPackageCode.HEADER.size + packed
        if magic != ShaderPackageCode.MAGIC or version != ShaderPackageCode.VERSION or head > len(self.package):
            raise self.damaged()
        self.index = zstd.decompress(self.package[ShaderPackageCode.HEADER.size : head])
        if len(self.index) != length:
            raise self.damaged()

        self.skip_text()
        for _ in range(self.take("B")):
            self.skip_text()
            self.skip_texts(self.take("B"))
            self.skip_text()
        for _ in range(self.take("H")):
            self.skip_property()
        self.take("Q")
        if self.take("B") == 1:
            self.skip_texts(self.take("B"))
        for _ in range(self.take("B")):
            self.take("B")

        self.dictionaries = [self.take_part() for _ in range(self.take("B"))]
        self.chunks = [(*self.take_part(), self.take("B")) for _ in range(self.take("I"))]
        self.sources = [self.take_source() for _ in range(self.take("I"))]
        area = len(self.package) - head
        if any(offset + size > area for offset, size in [*self.dictionaries, *((offset, size) for offset, size, _ in self.chunks)]):
            raise self.damaged()
        if any(chunk >= len(self.chunks) for _, chunk in self.sources) or any(dictionary > len(self.dictionaries) for _, _, dictionary in self.chunks):
            raise self.damaged()
        return head

    def take(self, form: str) -> int:
        value = struct.unpack_from(f"<{form}", self.index, self.position)[0]
        self.position += struct.calcsize(f"<{form}")
        return value

    def take_part(self) -> tuple[int, int]:
        """The place and the size of a compressed part, before the size that it unpacks to."""
        offset, size, _ = (self.take("I") for _ in range(3))
        return offset, size

    def take_source(self) -> tuple[int, int]:
        """The language and the chunk of a source, before its place, its size and the size of its library in the chunk."""
        target, chunk = self.take("B"), self.take("I")
        for _ in range(3):
            self.take("I")
        return target, chunk

    def skip_text(self) -> None:
        size = self.take("H")
        self.position += size

    def skip_texts(self, count: int) -> None:
        for _ in range(count):
            self.skip_text()

    def skip_property(self) -> None:
        """The name, the marks, the range where it has one, the choices and the two texts of a property."""
        self.skip_text()
        if self.take("B") & ShaderPackageCode.RANGE:
            self.take("Q")
        self.skip_texts(self.take("B"))
        self.skip_text()
        self.skip_text()
