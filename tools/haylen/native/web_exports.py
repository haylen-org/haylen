from collections.abc import Iterable
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.wasm_module import WasmModule
from haylen.toolchains.emscripten import Emscripten


class WebExports:
    """The list of the symbols that the dynamic runtime of the web SDK exports to the side modules of the engine parts of plugins: every symbol that a static library of its tree needs and that no library of the tree defines, which is what the engine and its dependencies take from the C and C++ libraries of Emscripten. A prebuilt engine part reaches the engine through the tables of the plugin contract alone, so the C and C++ libraries are all that a side module imports from the runtime, and the link of the runtime exports each listed symbol that it defines. The names that the linked runtime really offers sit in the slice of the dynamic runtime of the web SDK, where `haylen plugin package` checks the imports of every side module against it."""

    FILE = "haylen-dynamic-exports.txt"
    # The option that makes the linker export a symbol that the runtime or one of the libraries that it links defines, which it then takes from that library.
    OPTION = "-Wl,--export-if-defined="
    # The functions of the C library that every runtime offers, whether or not the engine calls them, since the code of plugins and of the libraries that they link calls them: the mathematics, in both precisions, the memory and the strings, the kinds of characters, the numbers in texts, the sorting and the formatting.
    MATHEMATICS = frozenset(
        [
            "acos",
            "acosh",
            "asin",
            "asinh",
            "atan",
            "atan2",
            "atanh",
            "cbrt",
            "ceil",
            "copysign",
            "cos",
            "cosh",
            "erf",
            "erfc",
            "exp",
            "exp2",
            "expm1",
            "fabs",
            "fdim",
            "floor",
            "fma",
            "fmax",
            "fmin",
            "fmod",
            "frexp",
            "hypot",
            "ilogb",
            "ldexp",
            "lgamma",
            "llrint",
            "llround",
            "log",
            "log10",
            "log1p",
            "log2",
            "logb",
            "lrint",
            "lround",
            "modf",
            "nan",
            "nearbyint",
            "nextafter",
            "pow",
            "remainder",
            "remquo",
            "rint",
            "round",
            "scalbln",
            "scalbn",
            "sin",
            "sincos",
            "sinh",
            "sqrt",
            "tan",
            "tanh",
            "tgamma",
            "trunc",
        ]
    )
    STRINGS = frozenset(
        [
            "memchr",
            "memcmp",
            "memcpy",
            "memmove",
            "memset",
            "strcasecmp",
            "strcat",
            "strchr",
            "strcmp",
            "strcpy",
            "strcspn",
            "strdup",
            "strlen",
            "strncasecmp",
            "strncat",
            "strncmp",
            "strncpy",
            "strndup",
            "strnlen",
            "strpbrk",
            "strrchr",
            "strspn",
            "strstr",
            "strtok",
            "strtok_r",
        ]
    )
    GENERAL = frozenset(
        [
            "abort",
            "abs",
            "aligned_alloc",
            "atof",
            "atoi",
            "atol",
            "bsearch",
            "calloc",
            "free",
            "isalnum",
            "isalpha",
            "iscntrl",
            "isdigit",
            "isgraph",
            "islower",
            "isprint",
            "ispunct",
            "isspace",
            "isupper",
            "isxdigit",
            "labs",
            "llabs",
            "malloc",
            "posix_memalign",
            "qsort",
            "rand",
            "realloc",
            "srand",
            "strtod",
            "strtof",
            "strtol",
            "strtoll",
            "strtoul",
            "strtoull",
            "time",
            "tolower",
            "toupper",
        ]
    )
    # The compiler calls the smaller forms by itself where a format prints no number with a fraction.
    FORMATTING = frozenset(
        [
            "__small_fprintf",
            "__small_printf",
            "__small_sprintf",
            "__small_vsnprintf",
            "__small_vsprintf",
            "fiprintf",
            "fprintf",
            "fwrite",
            "iprintf",
            "printf",
            "putchar",
            "puts",
            "siprintf",
            "snprintf",
            "sprintf",
            "sscanf",
            "vsiprintf",
            "vsniprintf",
            "vsnprintf",
            "vsprintf",
            "vsscanf",
        ]
    )
    C_LIBRARY = MATHEMATICS | {f"{name}f" for name in MATHEMATICS} | STRINGS | GENERAL | FORMATTING
    # The archives of the C++ library in the form that the runtime links, with those of its exceptions, which are the ones of WebAssembly. The runtime offers the whole of it, since Emscripten keeps the libraries of its system in the one main module and links none into a side module, where a copy in each plugin would also repeat the state of the exceptions, the locales and the memory.
    CXX_ARCHIVES = ("libc++-wasmexcept", "libc++abi-wasmexcept", "libunwind-wasmexcept")
    # What the dynamic linker of Emscripten gives every side module itself: its memory, its table, the bases of its data and functions, and the stack pointer, which the runtime exports without a name in the list.
    STACK = "__stack_pointer"
    LINKER = frozenset({"memory", "__indirect_function_table", "__memory_base", "__table_base", STACK})
    # The tags of the C++ exceptions and of `longjmp`, which a side module that throws or jumps shares with the runtime.
    TAGS = ("__cpp_exception", "__c_longjmp")

    @staticmethod
    def cxx_library(context: ToolingContext) -> frozenset[str]:
        """The names that the C++ library of Emscripten defines, among them the code of its templates that the headers leave to it, such as the one of `std::string`."""
        archives = Emscripten.system_libraries(context, WebExports.CXX_ARCHIVES)
        output = context.process.capture([Emscripten.tool("llvm-nm"), "-P", "-g", *archives])
        return frozenset(symbol.name for symbol in EnginePartSymbols.parse(output) if not symbol.undefined)

    @staticmethod
    def of(symbols: Iterable[EnginePartSymbols.Symbol], cxx_library: Iterable[str]) -> tuple[str, ...]:
        """The names that the libraries need and do not define, with those of the C and the C++ library that every runtime offers, in order."""
        needed = set()
        defined = set()
        for symbol in symbols:
            if symbol.undefined:
                needed.add(symbol.name)
            else:
                defined.add(symbol.name)
        return tuple(sorted({*(needed - defined), *WebExports.TAGS, *WebExports.C_LIBRARY, *cxx_library}))

    @staticmethod
    def offered(names: Iterable[str], runtime: Path) -> tuple[str, ...]:
        """The names that a side module finds in the linked runtime, those that it exports and those of the functions of its script, which it imports itself. Fails when the runtime does not export its stack pointer, without which no side module loads."""
        module = WasmModule.load(runtime)
        if WebExports.STACK not in module.exports:
            raise BuildError(
                f'The dynamic runtime `{Repository.shown(runtime)}` does not export its stack pointer, so no engine part of a plugin loads in it. Its link dropped the export, as Emscripten does from "-O3" on.'
            )
        return tuple(sorted(set(names) & {*module.exports, *module.imports}))

    @staticmethod
    def write(path: Path, names: Iterable[str]) -> None:
        """Writes the option that exports each name in a line of its own, the form of the response files of Emscripten, whose link of the runtime takes the whole list from the file."""
        path.write_text("".join(f"{WebExports.OPTION}{name}\n" for name in names), encoding="utf-8")

    @staticmethod
    def read(path: Path) -> frozenset[str]:
        if not path.is_file():
            raise BuildError(f'The web SDK lacks the list of the exports of its dynamic runtime, `{Repository.shown(path)}`. Build it again with "haylen sdk build --target web --dynamic-runtime".')
        return frozenset(line.removeprefix(WebExports.OPTION) for line in path.read_text(encoding="utf-8").splitlines())

    @staticmethod
    def check(title: str, file: Path, imports: Iterable[str], exports: frozenset[str]) -> None:
        """Fails when a side module imports a symbol that the dynamic runtime does not export, naming each one."""
        missing = sorted(set(imports) - exports - WebExports.LINKER)
        if missing:
            lines = "\n".join(f'  It needs "{name}", which the dynamic runtime of the web SDK does not export.' for name in missing)
            raise BuildError(
                f"The {title} `{Repository.shown(file)}` cannot ship as a prebuilt engine part, since the dynamic runtime offers the C++ library and a part of the C library. Bring the code of each one with the part or call another function:\n{lines}"
            )
