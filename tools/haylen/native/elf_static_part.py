from dataclasses import dataclass
from pathlib import Path

from haylen.core.process import Process
from haylen.native.engine_part_symbols import EnginePartSymbols


@dataclass(frozen=True)
class ElfStaticPart:
    """Turns the static library of an engine part of an ELF target, Android or Linux, into the static library of one object whose only global symbol is the entry, with the LLVM tools of the toolchain of the target: `ld.lld -r` joins its objects, `llvm-objcopy` makes every other defined symbol local and `llvm-ar` archives the object, so no symbol of the part or of the libraries it bundles meets a symbol of the app. It checks the library before and after by the rules of `EnginePartSymbols`."""

    process: Process
    linker: Path
    objcopy: Path
    archiver: Path
    nm: Path

    def localize(self, title: str, archive: Path, entry: str, output: Path) -> Path:
        EnginePartSymbols.check_bitcode(title, archive)
        joined = output.with_suffix(".o")
        output.parent.mkdir(parents=True, exist_ok=True)
        output.unlink(missing_ok=True)
        self.process.run([self.linker, "-r", "--whole-archive", archive, "-o", joined])
        self.process.run([self.objcopy, f"--keep-global-symbol={entry}", joined])
        self.process.run([self.archiver, "rcs", output, joined])
        joined.unlink()
        EnginePartSymbols.check(title, output, EnginePartSymbols.parse(self.process.capture([self.nm, "-P", "-g", output])), entry)
        return output

    def check_shared(self, title: str, library: Path, entry: str) -> Path:
        """Checks that a shared library exports the entry alone among its dynamic symbols."""
        EnginePartSymbols.check(title, library, EnginePartSymbols.parse(self.process.capture([self.nm, "-P", "-g", "-D", library])), entry)
        return library
