import re
from pathlib import Path


class LuaReferenceNames:
    """The names that a page of the Lua reference gives its API, its functions, methods, events, properties, options, keys and fields, without their dimension, each with the types of the sections that name it, so the references of 2D and 3D compare word by word."""

    HEADING = re.compile(r"^(?P<level>#{2,5}) (?P<title>.+)$")
    CALL = re.compile(r"(?P<owner>\w+[.:])?(?P<name>[A-Za-z_]\w*)(?:\((?P<parameters>[^)]*)\))?")
    PARAMETER = re.compile(r"[A-Za-z_]\w*")
    NAME = re.compile(r"`'?([A-Za-z_]\w*)'?[`(]")
    DIMENSION = re.compile(r"(?:2D|3D|2d|3d)$")
    # The first cell of the header of a table whose rows each name a member of the API.
    NAMING_TABLES = frozenset({"Property", "Option", "Key", "Field", "Member", "Event", "Type", "Kind", "Method"})

    @staticmethod
    def calls(title: str) -> list[str]:
        """Splits a heading into the calls it names, such as `crowd:position(id), crowd:velocity(id) and crowd:target(id)`, keeping the commas between parentheses."""
        parts = []
        depth = 0
        current = ""
        for char in title:
            depth += (char == "(") - (char == ")")
            current += char
            if depth == 0 and current.endswith((", ", " and ")):
                parts.append(current.removesuffix(", ").removesuffix(" and "))
                current = ""
        parts.append(current)
        return parts

    @staticmethod
    def read(path: Path, parameters: bool) -> dict[str, set[str]]:
        """Returns each name of the reference without its dimension, with the types of the sections that name it, and with the parameters of its functions when `parameters` is true. A heading names a function or a method when it calls it, and a property when it names it on its owner, such as `mesh.tileCount`."""
        found: dict[str, set[str]] = {}
        section = ""
        table = None
        for line in path.read_text(encoding="utf-8").splitlines():
            heading = LuaReferenceNames.HEADING.match(line)
            if heading:
                table = None
                title = heading.group("title")
                first = LuaReferenceNames.CALL.match(title)
                if len(heading.group("level")) == 2 and first:
                    section = LuaReferenceNames.DIMENSION.sub("", first.group("name"))
                for part in LuaReferenceNames.calls(title):
                    call = LuaReferenceNames.CALL.match(part)
                    if call is None or (call.group("owner") is None and call.group("parameters") is None):
                        continue
                    words = [call.group("name")]
                    if parameters and call.group("parameters"):
                        words += LuaReferenceNames.PARAMETER.findall(call.group("parameters"))
                    for word in words:
                        found.setdefault(LuaReferenceNames.DIMENSION.sub("", word), set()).add(section)
                continue
            if not line.startswith("|"):
                table = None
                continue
            first = line.split("|")[1].strip()
            if first in LuaReferenceNames.NAMING_TABLES:
                table = first
                continue
            if table is None or first.startswith("---"):
                continue
            for name in LuaReferenceNames.NAME.findall(first):
                found.setdefault(LuaReferenceNames.DIMENSION.sub("", name), set()).add(section)
        return found
