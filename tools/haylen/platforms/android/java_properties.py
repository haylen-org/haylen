import re
from types import MappingProxyType


class JavaProperties:
    """Writes and reads the values of Java properties files, which Gradle and the JDK read as ISO 8859-1 text with backslash escapes, so any text survives a round trip."""

    LINE_END = re.compile(r"\r\n|\r|\n")
    SPACE = " \t\f"
    # A key ends at the first equals sign, colon or space without a backslash in front of it.
    ENTRY = re.compile(r"((?:\\.|[^\\=: \t\f])*)[ \t\f]*[=:]?[ \t\f]*(.*)", re.DOTALL)
    ESCAPE = re.compile(r"\\(?:u([0-9a-fA-F]{4})|(.))", re.DOTALL)
    CONTROLS = MappingProxyType({"t": "\t", "n": "\n", "r": "\r", "f": "\f"})

    @staticmethod
    def escape(value: str) -> str:
        units = value.replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r").encode("utf-16-be")
        codes = (int.from_bytes(units[index : index + 2], "big") for index in range(0, len(units), 2))
        return "".join(chr(code) if code < 0x80 else f"\\u{code:04x}" for code in codes)

    @staticmethod
    def line(key: str, value: str) -> str:
        return f"{key}={JavaProperties.escape(value)}"

    @staticmethod
    def read(text: str) -> dict[str, str]:
        """Reads the entries of a properties file as Java does, such as one that a person wrote, with its comments, the values that go on over several lines and the escapes, keeping the trailing spaces of a value."""
        values = {}
        for line in JavaProperties.logical_lines(text):
            entry = JavaProperties.ENTRY.fullmatch(line)
            values[JavaProperties.unescape(entry[1])] = JavaProperties.unescape(entry[2])
        return values

    @staticmethod
    def logical_lines(text: str) -> list[str]:
        """The entries of a properties file, each on one line without the space in front of it. A backslash that ends a line joins it with the next one, and a comment or an empty line holds no entry."""
        entries = []
        held = ""
        for line in JavaProperties.LINE_END.split(text):
            part = line.lstrip(JavaProperties.SPACE)
            if not held and (not part or part.startswith(("#", "!"))):
                continue
            held += part
            if (len(held) - len(held.rstrip("\\"))) % 2 == 1:
                held = held[:-1]
                continue
            entries.append(held)
            held = ""
        return [*entries, held] if held else entries

    @staticmethod
    def unescape(value: str) -> str:
        """Replaces the escapes of a key or a value. A backslash in front of any other character than those of the escapes only leaves."""
        decoded = JavaProperties.ESCAPE.sub(lambda match: chr(int(match[1], 16)) if match[1] else JavaProperties.CONTROLS.get(match[2], match[2]), value)
        return decoded.encode("utf-16", "surrogatepass").decode("utf-16", "replace")
