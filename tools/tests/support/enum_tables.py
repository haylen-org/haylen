import re


class EnumTables:
    """Reads the tables of the names of enums in a C++ source: the `core::EnumNames` specializations with their names, the classes that derive `core::EnumTable` for a file format of others, and the tables of names that live anywhere else."""

    BRACE = re.compile(r"[{}]")
    # A specialization of the names of one enum, with the body that holds its names.
    SPECIALIZATION = re.compile(r"template <> struct EnumNames<([^\n]+?)> : EnumTable<[^\n]+?> \{(.*?)\n[ \t]*\};", re.S)
    # Any specialization of the names of an enum, whatever its shape.
    ANY_SPECIALIZATION = re.compile(r"template <> struct EnumNames<")
    # A class that derives the lookup of names, whose body may hold a table.
    TABLE_CLASS = re.compile(r"(?:class|struct) (\w+)(?: final)? : (?:public )?(?:haylen::)?(?:core::)?EnumTable<[^{;]*\{")
    # One name of a table, the name and the value of the enum that it names.
    ENTRY = re.compile(r'\{"([^"]*)",\s*((?:\w+::)*)([A-Z]\w*)\}')
    # A table of names that pairs a name with a value of an enum.
    PAIR_TABLE = re.compile(r"std::pair<std::string_view, (?:(?:\w+::)*[A-Z]\w*)>")
    # A table of names that a value of an enum indexes.
    INDEXED_TABLE = re.compile(r"std::array<std::string_view, [^>]+> (k\w*Names)\b")
    # A comparison of an expression with a quoted word, such as `kind == "key"`.
    COMPARE = re.compile(r'((?:[\w.*]|->|\[\w*\]|\(\))+)\s*[=!]=\s*"([A-Za-z]\w*)"')
    # The values of an enum, written until its closing brace.
    ENUM = r"enum (?:class )?{name}\b[^{{;]*\{{(.*?)\}}"

    @staticmethod
    def body_end(text: str, opening: int) -> int:
        depth = 0
        for brace in EnumTables.BRACE.finditer(text, opening):
            depth += 1 if brace.group() == "{" else -1
            if depth == 0:
                return brace.start()
        return len(text)

    @staticmethod
    def table_spans(text: str) -> list[tuple[int, int]]:
        spans = [(match.start(), EnumTables.body_end(text, match.end() - 1)) for match in EnumTables.TABLE_CLASS.finditer(text)]
        return spans + [(match.start(), match.end()) for match in EnumTables.SPECIALIZATION.finditer(text)]

    @staticmethod
    def outside(spans: list[tuple[int, int]], position: int) -> bool:
        return not any(start <= position < end for start, end in spans)

    @staticmethod
    def specializations(text: str) -> list[tuple[str, list[tuple[str, str]]]]:
        found = []
        for match in EnumTables.SPECIALIZATION.finditer(text):
            entries = [(name, value) for name, _, value in EnumTables.ENTRY.findall(match.group(2))]
            found.append((match.group(1), entries))
        return found

    @staticmethod
    def enum_values(text: str, enum: str) -> list[str] | None:
        last = enum.split("::")[-1]
        matches = re.findall(EnumTables.ENUM.format(name=re.escape(last)), text, re.S)
        if len(matches) != 1:
            return None
        body = re.sub(r"//[^\n]*", "", matches[0])
        return [value.split("=")[0].strip() for value in body.split(",") if value.strip()]

    @staticmethod
    def declares(text: str, enum: str) -> bool:
        last = enum.split("::")[-1]
        return re.search(EnumTables.ENUM.format(name=re.escape(last)), text, re.S) is not None

    @staticmethod
    def stray_tables(text: str) -> list[str]:
        """The tables of names that lie outside a specialization and outside a class that derives `core::EnumTable`."""
        spans = EnumTables.table_spans(text)
        stray = [f'the name "{match.group(1)}" of "{match.group(3)}"' for match in EnumTables.ENTRY.finditer(text) if match.group(2) and EnumTables.outside(spans, match.start())]
        stray += [f'a table of "{match.group(0)}"' for match in EnumTables.PAIR_TABLE.finditer(text) if EnumTables.outside(spans, match.start())]
        stray += [f'the table "{match.group(1)}"' for match in EnumTables.INDEXED_TABLE.finditer(text)]
        return stray

    @staticmethod
    def expected_name(value: str) -> str:
        """The name of a value, which is the value with a lowercase first letter and with the dimension that ends it in lowercase, as the Lua names of one dimension write it."""
        name = value[0].lower() + value[1:]
        return re.sub(r"([23])D$", r"\1d", name)

    @staticmethod
    def name_problems(enum: str, entries: list[tuple[str, str]], values: list[str] | None) -> list[str]:
        problems = [f'names "{value}" as "{name}" instead of "{EnumTables.expected_name(value)}"' for name, value in entries if name != EnumTables.expected_name(value)]
        named = [value for _, value in entries]
        problems += [f'names "{value}" twice' for value in sorted({value for value in named if named.count(value) > 1})]
        if values is not None:
            problems += [f'gives no name to "{value}"' for value in values if value not in named]
        return problems

    @staticmethod
    def tables(text: str) -> list[tuple[str, set[str]]]:
        """Every table of names of a source, the specializations by their enum and the classes that derive `core::EnumTable` by their text, each with its names."""
        found = [(enum, {name for name, _ in entries}) for enum, entries in EnumTables.specializations(text)]
        for match in EnumTables.TABLE_CLASS.finditer(text):
            body = text[match.end() : EnumTables.body_end(text, match.end() - 1)]
            found.append((match.group(1), {name for name, _, _ in EnumTables.ENTRY.findall(body)}))
        return found

    @staticmethod
    def hand_compares(text: str, tables: list[tuple[str, set[str]]]) -> list[str]:
        """The expressions that a source compares by hand with two names or more of one table, which the lookup of that table reads instead."""
        if not tables:
            return []
        words: dict[str, set[str]] = {}
        for match in EnumTables.COMPARE.finditer(text):
            words.setdefault(match.group(1), set()).add(match.group(2))
        found = []
        for expression, compared in sorted(words.items()):
            for enum, names in tables:
                shared = sorted(compared & names)
                if len(shared) > 1:
                    found.append(f'compares "{expression}" by hand with the names {", ".join(shared)} of {enum}')
        return found
