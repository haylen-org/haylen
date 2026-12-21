import re
from pathlib import Path


class LuaReferenceNames:
    """The names that a page of the Lua reference gives its API, its functions, methods, events, properties, options, keys and fields, without their dimension, each with the types of the sections that name it, so the references of 2D and 3D compare word by word."""

    HEADING = re.compile(r"^(?P<level>#{2,5}) (?:\w+[.:])?(?P<name>[A-Za-z_]\w*)(?:\((?P<parameters>[^)]*)\))?")
    PARAMETER = re.compile(r"[A-Za-z_]\w*")
    NAME = re.compile(r"`'?([A-Za-z_]\w*)'?[`(]")
    DIMENSION = re.compile(r"(?:2D|3D|2d|3d)$")
    # The first cell of the header of a table whose rows each name a member of the API.
    NAMING_TABLES = frozenset({"Property", "Option", "Key", "Field", "Member", "Event", "Type", "Kind", "Method"})

    @staticmethod
    def read(path: Path, parameters: bool) -> dict[str, set[str]]:
        """Returns each name of the reference without its dimension, with the types of the sections that name it, and with the parameters of its functions when `parameters` is true."""
        found: dict[str, set[str]] = {}
        section = ""
        table = None
        for line in path.read_text(encoding="utf-8").splitlines():
            heading = LuaReferenceNames.HEADING.match(line)
            if heading:
                table = None
                if len(heading.group("level")) == 2:
                    section = LuaReferenceNames.DIMENSION.sub("", heading.group("name"))
                if heading.group("parameters") is not None:
                    words = [heading.group("name")]
                    if parameters:
                        words += LuaReferenceNames.PARAMETER.findall(heading.group("parameters"))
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
