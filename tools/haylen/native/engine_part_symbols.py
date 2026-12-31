import re
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository


class EnginePartSymbols:
    """The rules that every prebuilt engine part keeps, whatever the format of its binary, which `haylen plugin package` checks on the symbols that the `nm` of the toolchain of each target lists in the portable form of `nm -P`. A static library holds no object of LLVM bitcode, which only the compiler that wrote it reads, defines no global symbol besides its entries, or on the web, where no tool makes a symbol local, none that does not carry the namespace of the plugin, and a shared library exports its entries alone. No binary needs a C++ name of the engine or of Varn, which only the source-only services of the engine reach, or the Lua C API, since a prebuilt part never receives a Lua state."""

    # The first bytes of an object of LLVM bitcode, plain or in the wrapper of Apple platforms.
    BITCODE = (b"BC\xc0\xde", b"\xde\xc0\x17\x0b")
    ARCHIVE = b"!<arch>\n"
    # The kinds of `nm -P` that a symbol defines without being weak.
    STRONG = frozenset("TDBRSCAIu")
    # The C++ namespaces whose names no prebuilt part may need.
    ENGINE_NAMESPACES = ("haylen", "varn")
    LUA = re.compile(r"(lua|luaL|luaopen)_\w+")
    # The special names of the Itanium ABI around a name, such as the vtable, the type info, guard variables and thunks.
    SPECIAL = re.compile(r"(?:T[VTIS]|G[VR]|T[HW]|Thn?\d+_|Tvn?\d+_n?\d+_)*")

    @dataclass(frozen=True)
    class Symbol:
        """One symbol of `nm -P`, by its name without the underscore that Mach-O puts in front of C names, and its kind letter."""

        name: str
        kind: str

        @property
        def undefined(self) -> bool:
            return self.kind == "U"

        @property
        def strong(self) -> bool:
            return self.kind in EnginePartSymbols.STRONG

    @staticmethod
    def parse(output: str, *, underscored: bool = False) -> tuple[EnginePartSymbols.Symbol, ...]:
        """Reads the lines of `nm -P -g`, `name kind [value [size]]`, skipping the headers of the members of an archive, and removes the leading underscore of every name on Mach-O."""
        symbols = []
        for line in output.splitlines():
            fields = line.split()
            if len(fields) < 2 or line.endswith(":"):
                continue
            name = fields[0][1:] if underscored and fields[0].startswith("_") else fields[0]
            symbols.append(EnginePartSymbols.Symbol(name, fields[1]))
        return tuple(symbols)

    @staticmethod
    def bitcode_members(archive: Path) -> list[str]:
        """The members of a static library that hold LLVM bitcode, which link-time optimization writes."""
        data = archive.read_bytes()
        if not data.startswith(EnginePartSymbols.ARCHIVE):
            raise BuildError(f"The file `{Repository.shown(archive)}` is not a static library.")
        found = []
        offset = len(EnginePartSymbols.ARCHIVE)
        while offset + 60 <= len(data):
            header = data[offset : offset + 60]
            name = header[:16].decode("ascii", "replace").strip()
            size = int(header[48:58].decode("ascii").strip())
            body = data[offset + 60 : offset + 60 + size]
            # A BSD archive keeps a long name at the start of the member, after `#1/` and its length.
            if name.startswith("#1/"):
                length = int(name[3:])
                name = body[:length].rstrip(b"\0").decode("utf-8", "replace")
                body = body[length:]
            if body.startswith(EnginePartSymbols.BITCODE):
                found.append(name.rstrip("/"))
            offset += 60 + size + size % 2
        return found

    @staticmethod
    def in_namespace(name: str, namespace: str) -> bool:
        """Whether an Itanium C++ name lies in a namespace, such as `_ZN6haylen4core6Engine5frameEv` in `haylen`, the vtable or type info of a class of it, or a static local of one of its functions."""
        if not name.startswith("_Z"):
            return False
        rest = name[2:]
        rest = rest[EnginePartSymbols.SPECIAL.match(rest).end() :]
        rest = rest.removeprefix("Z")
        nested = re.match(r"N[rVK]*[RO]?", rest)
        if nested is None:
            return False
        return rest[nested.end() :].startswith(f"{len(namespace)}{namespace}")

    @staticmethod
    def belongs(name: str, namespace: str) -> bool:
        """Whether a name is one of the plugin alone, a C++ name of its namespace or a C name that starts with the namespace and an underscore."""
        return EnginePartSymbols.in_namespace(name, namespace) or name.startswith(f"{namespace}_")

    @staticmethod
    def strangers(names: list[str], namespace: str) -> list[str]:
        """One sentence for all the names that another library of the page may define too, which a library that the part links often brings by the dozen: the first of them, how many more there are and what to do."""
        if not names:
            return []
        more = f" and {len(names) - 1} more global symbols" if len(names) > 1 else ""
        return [
            f'It defines "{names[0]}"{more} outside the namespace "{namespace}" of the plugin, and a page links every library into one program, where another library may define the same name. Compile the library that defines it with the prefix "{namespace}_" in front of its C names, or put its C++ code into the namespace "{namespace}".'
        ]

    @staticmethod
    def problems(symbols: tuple[EnginePartSymbols.Symbol, ...], entries: tuple[str, ...], *, namespace: str | None = None) -> list[str]:
        """The rules that a list of symbols breaks: every strong global symbol is an entry, or belongs to `namespace` where the format keeps every global, and no undefined symbol names the engine, Varn or the Lua C API."""
        found = []
        defined = [symbol for symbol in symbols if symbol.strong]
        found += [f'It does not define the entry "{entry}".' for entry in entries if not any(symbol.name == entry for symbol in defined)]
        others = [symbol.name for symbol in defined if symbol.name not in entries]
        if namespace is None:
            found += [f'It defines the global symbol "{name}" besides its entries, which another library of the app may define too.' for name in others]
        else:
            found += EnginePartSymbols.strangers([name for name in others if not EnginePartSymbols.belongs(name, namespace)], namespace)
        for symbol in symbols:
            if not symbol.undefined:
                continue
            if any(EnginePartSymbols.in_namespace(symbol.name, engine) for engine in EnginePartSymbols.ENGINE_NAMESPACES):
                found.append(
                    f'It needs "{symbol.name}" of the C++ API of the engine, which changes with every build of the engine. Reach the engine through the services of the plugin contract alone.'
                )
            elif EnginePartSymbols.LUA.fullmatch(symbol.name):
                found.append(f'It needs "{symbol.name}" of the Lua C API, and a prebuilt part never receives a Lua state. Reach Lua through the types and services of the plugin contract.')
        return found

    @staticmethod
    def check(title: str, file: Path, symbols: tuple[EnginePartSymbols.Symbol, ...], entries: tuple[str, ...], *, namespace: str | None = None) -> None:
        """Fails with every rule that the symbols of a binary break, naming what it is and its file."""
        found = EnginePartSymbols.problems(symbols, entries, namespace=namespace)
        if found:
            lines = "\n".join(f"  {problem}" for problem in found)
            raise BuildError(f"The {title} `{Repository.shown(file)}` cannot ship as a prebuilt engine part:\n{lines}")

    @staticmethod
    def check_exports(title: str, file: Path, exports: list[str], entries: tuple[str, ...]) -> None:
        """Fails when a shared library exports more than its entries, or lacks one of them."""
        found = [f'It does not export the entry "{entry}".' for entry in entries if entry not in exports]
        found += [f'It exports "{name}" besides its entries. Build it with hidden visibility, so it exports its entries alone.' for name in exports if name not in entries]
        if found:
            lines = "\n".join(f"  {problem}" for problem in found)
            raise BuildError(f"The {title} `{Repository.shown(file)}` cannot ship as a prebuilt engine part:\n{lines}")

    @staticmethod
    def check_bitcode(title: str, archive: Path) -> None:
        members = EnginePartSymbols.bitcode_members(archive)
        if members:
            names = ", ".join(f'"{member}"' for member in members)
            raise BuildError(
                f"The {title} `{Repository.shown(archive)}` holds objects of LLVM bitcode, {names}, which only the compiler that wrote them links. Build the engine part without link-time optimization."
            )

    @staticmethod
    def namespace(identifier: str) -> str:
        """The C++ namespace of a plugin, its id with underscores and the ending `_plugin`, such as `camera_scanner_plugin` for `camera-scanner`, which `haylen plugin new` gives its C++, so no id gives a keyword of C++ or a name of the C library."""
        return f"{identifier.replace('-', '_')}_plugin"
