from dataclasses import dataclass
from pathlib import Path

from haylen.core.process import Process
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.linked_archives import LinkedArchives


@dataclass(frozen=True)
class ElfStaticPart:
    """Turns the static library of an engine part of an ELF target, Android or Linux, into the static library of one object whose only global symbol is the entry, with the LLVM tools of the toolchain of the target: `ld.lld -r` joins its objects with those that they call of the static libraries that the part links, `llvm-objcopy` makes every other defined symbol local and `llvm-ar` archives the object, so no symbol of the part or of the libraries it bundles meets a symbol of the app. It checks the library before and after by the rules of `EnginePartSymbols`."""

    process: Process
    linker: Path
    objcopy: Path
    archiver: Path
    nm: Path

    def localize(self, title: str, archive: Path, entries: tuple[str, ...], output: Path) -> Path:
        linked = LinkedArchives.of(archive)
        for library in (archive, *linked):
            EnginePartSymbols.check_bitcode(title, library)
        joined = output.with_suffix(".o")
        output.parent.mkdir(parents=True, exist_ok=True)
        output.unlink(missing_ok=True)
        self.process.run([self.linker, "-r", "--whole-archive", archive, "--no-whole-archive", *linked, "-o", joined])
        self.process.run([self.objcopy, *(f"--keep-global-symbol={entry}" for entry in entries), joined])
        self.process.run([self.archiver, "rcs", output, joined])
        joined.unlink()
        EnginePartSymbols.check(title, output, EnginePartSymbols.parse(self.process.capture([self.nm, "-P", "-g", output])), entries)
        return output

    def check_shared(self, title: str, library: Path, entries: tuple[str, ...]) -> Path:
        """Checks that a shared library exports its entries alone among its dynamic symbols."""
        EnginePartSymbols.check(title, library, EnginePartSymbols.parse(self.process.capture([self.nm, "-P", "-g", "-D", library])), entries)
        return library
