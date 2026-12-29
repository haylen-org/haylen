import re
from collections.abc import Iterator

from haylen.engine.api_fact import ApiFact


class ReferenceApi:
    """The facts of a Lua module, read from its page in `docs/lua-api/`: the functions and methods of its headings with their arguments, and the options, keys, properties, fields, events, codes and values of its tables, with their types, defaults and access. The tests of the Lua layer hold the pages to the names that the module and its types have at run time."""

    PAGE = re.compile(r"^# .*`(haylen(?:\.\w+)?)`", re.MULTILINE)
    HEADING = re.compile(r"(#{2,5}) +(.+?) *")
    CALL = re.compile(r"([A-Za-z][\w.]*(?:[.:]\w+)?)\(([^()]*)\)")
    # A heading of one name, such as the kind of a component or a type, names what the tables under it belong to.
    NAME = re.compile(r"`?([A-Za-z]\w*)`?")
    CODE = re.compile(r"`([^`]+)`")
    LINK = re.compile(r"\[([^\]]*)\]\([^)]*\)")
    CELL = re.compile(r"(?<!\\)\|")
    # The headings that every type shares, whose tables belong to the type of the section around them.
    SHARED = frozenset({"Properties", "Events", "Errors", "Functions", "Methods"})
    # The first columns that name parts of the API, each by the word of its facts.
    NAMED = ("option", "key", "property", "field", "event", "code", "kind", "state", "member", "parameter")
    # The columns that tell what the listener of an event receives.
    GIVEN = ("fields", "values", "value", "data", "listener arguments")
    # The one argument that may come to a function later, since a call without it stays as it was.
    LATER = "options"

    def __init__(self, page: str) -> None:
        self.page = page
        found = ReferenceApi.PAGE.search(page)
        self.module = found.group(1) if found is not None else None

    def facts(self) -> Iterator[ApiFact]:
        """The facts of the page, or none for a page that describes no module."""
        if self.module is not None:
            yield from dict.fromkeys(self.read())

    def read(self) -> Iterator[ApiFact]:
        module = ApiFact(f"{self.module} module")
        yield module
        owner = module
        section = module
        header: list[str] = []
        code = False
        for line in self.page.splitlines():
            if line.startswith("```"):
                code = not code
            if code:
                continue
            heading = ReferenceApi.HEADING.fullmatch(line)
            if heading is not None:
                header = []
                calls = ReferenceApi.CALL.findall(heading.group(2).replace("`", ""))
                for name, arguments in calls:
                    owner = ApiFact(f"{self.module} function {name}", module.text)
                    yield owner
                    yield from ReferenceApi.arguments(owner, arguments)
                if not calls:
                    named = ReferenceApi.NAME.fullmatch(heading.group(2))
                    owner = section if named is None or named.group(1) in ReferenceApi.SHARED else ApiFact(f"{self.module} {named.group(1)}", module.text)
                if heading.group(1) == "##":
                    section = module if calls or named is None or named.group(1) in ReferenceApi.SHARED else owner
                    owner = section if not calls else owner
                continue
            if not line.startswith("|"):
                header = []
                continue
            cells = [cell.strip() for cell in ReferenceApi.CELL.split(line.strip().strip("|"))]
            if not header:
                header = [cell.lower() for cell in cells]
            elif not set("".join(cells)) <= set("-: ") and header[0] in ReferenceApi.NAMED:
                yield from ReferenceApi.row(owner, dict(zip(header, cells, strict=False)), header[0])

    @staticmethod
    def arguments(function: ApiFact, arguments: str) -> Iterator[ApiFact]:
        for place, name in enumerate((name.strip() for name in arguments.split(",") if name.strip()), start=1):
            argument = ApiFact(f"{function.text} argument {place} {name}", function.text)
            yield argument
            if name != ReferenceApi.LATER:
                yield argument.needed()

    @staticmethod
    def row(owner: ApiFact, cells: dict[str, str], kind: str) -> Iterator[ApiFact]:
        """The facts of a row, whose first cell may name several parts at once."""
        yield owner
        for name in ReferenceApi.CODE.findall(cells[kind]):
            base = ApiFact(f"{owner.text} {kind} {name}", owner.text)
            yield base
            for taken in ReferenceApi.words(cells.get("type", "")):
                yield ApiFact(f"{base.text} type {taken}", base.text)
            for value in ReferenceApi.CODE.findall(cells.get("default", "")):
                yield ApiFact(f"{base.text} default {value}", base.text)
            for access in ReferenceApi.words(cells.get("access", "")):
                yield ApiFact(f"{base.text} access {access}", base.text)
            if kind == "event":
                for column in ReferenceApi.GIVEN:
                    for given in ReferenceApi.CODE.findall(cells.get(column, "")):
                        yield ApiFact(f"{base.text} gives {given}", base.text)

    @staticmethod
    def words(cell: str) -> list[str]:
        """The alternatives of a cell, such as "integer" and "list" of "integer or list", without links and marks."""
        text = ReferenceApi.LINK.sub(r"\1", cell).replace("`", "")
        return [word.strip() for word in re.split(r",| or ", text) if word.strip()]
