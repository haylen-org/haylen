import re


class EnumTables:
    """Reads the tables of the names of enums in a C++ source, the `core::EnumNames` specializations with their names, and names what disagrees with the values of the enum."""

    # A specialization of the names of one enum, with the body that holds its names.
    SPECIALIZATION = re.compile(r"template <> struct EnumNames<([^\n]+?)> : EnumTable<[^\n]+?> \{(.*?)\n[ \t]*\};", re.S)
    # One name of a table, the name and the value of the enum that it names.
    ENTRY = re.compile(r'\{"([^"]*)",\s*((?:\w+::)*)([A-Z]\w*)\}')
    # The values of an enum, written until its closing brace.
    ENUM = r"enum (?:class )?{name}\b[^{{;]*\{{(.*?)\}}"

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
