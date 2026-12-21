import re
from collections.abc import Iterator
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.markdown_page import MarkdownPage


class LuaNamesTest:
    """The Lua API of 2D and of 3D is one API with one set of words, which the reference pages of their modules show: every function and method is `camelCase` and never starts with a verb that the vocabulary replaces, such as `create` for `new` or `add` and `register` for `add`, no function reads a state through a `get` or `is` prefix, which a property reads instead, and every option, event and enum name is `camelCase`."""

    PAGES = Repository.ROOT / "docs" / "lua-api"
    # The pages of the modules of one dimension, with the readers of formats and XR that belong to 3D.
    DIMENSION_PAGE = re.compile(r"^[a-z0-9-]+(2d|3d)\.md$")
    OTHER_PAGES = frozenset({"gltf.md", "tiled.md", "xr.md"})
    FUNCTION = re.compile(r"^#{3,4} `?([A-Za-z0-9_]+)([.:])([A-Za-z0-9_]+)\(([^)]*)\)")
    CAMEL = re.compile(r"^[a-z][A-Za-z0-9]*$")
    # The verbs that a function never starts with, by the verbs that take their place.
    FORBIDDEN = (
        ("create", '"new" for a free object or "add" for a part'),
        ("register", '"add"'),
        ("unregister", '"remove" or the "Connection"'),
        ("kill", '"stop", "cancel" or "remove"'),
        ("free", '"destroy" or "release"'),
        ("delete", '"destroy" or "remove"'),
        ("off", 'the "Connection"'),
        ("init", 'a "new" function'),
    )
    # A first cell of a table of options or keys, such as `restitution` or `frames[].duration`, and a function that a table holds, such as `begin(context, ray)`.
    OPTION_TABLES = frozenset({"Option", "Key", "Field"})
    OPTION = re.compile(r"^[a-z][A-Za-z0-9]*(\[\])?(\.[a-z][A-Za-z0-9]*)*(\([^)]*\))?$")
    EVENT = re.compile(r":on\('([^']+)'")
    # A string value of a table, such as `'positionAndLimits'`, besides colors and paths.
    VALUE = re.compile(r"`'([^'`#/.]+)'`")

    @staticmethod
    def pages() -> list[Path]:
        return sorted(page for page in LuaNamesTest.PAGES.glob("*.md") if LuaNamesTest.DIMENSION_PAGE.match(page.name) or page.name in LuaNamesTest.OTHER_PAGES)

    @staticmethod
    def functions(page: Path) -> Iterator[tuple[int, str, str, str]]:
        """Yields the line, the owner, the name and the arguments of every function and method that the page describes."""
        for number, line in MarkdownPage(page).prose():
            match = LuaNamesTest.FUNCTION.match(line)
            if match:
                yield number, match.group(1) + match.group(2), match.group(3), match.group(4).strip()

    @staticmethod
    def shown(page: Path, number: int) -> str:
        return f"{page.relative_to(Repository.ROOT)}:{number}"

    def test_the_reference_holds_the_pages_of_both_dimensions(self) -> None:
        names = {page.name for page in LuaNamesTest.pages()}
        assert {"graphics2d.md", "graphics3d.md", "physics2d.md", "physics3d.md", "nodes2d.md", "nodes3d.md"} <= names

    def test_every_function_speaks_the_words_of_the_lua_api(self) -> None:
        wrong = []
        for page in LuaNamesTest.pages():
            for number, owner, name, arguments in LuaNamesTest.functions(page):
                shown = LuaNamesTest.shown(page, number)
                if not LuaNamesTest.CAMEL.match(name):
                    wrong.append(f"{shown}: The function {owner}{name} is not camelCase.")
                for verb, replacement in LuaNamesTest.FORBIDDEN:
                    if re.match(rf"^{verb}([A-Z]|$)", name):
                        wrong.append(f"{shown}: The function {owner}{name} starts with {verb!r}, which the Lua API names with {replacement}.")
                if re.match(r"^(get|is|has)[A-Z]", name) and not arguments:
                    wrong.append(f"{shown}: The function {owner}{name} reads a state, which a property without the prefix reads.")
                if re.match(r"^get[A-Z]", name) and arguments:
                    wrong.append(f"{shown}: The function {owner}{name} keeps the prefix of a getter, which no name of Lua takes.")
        assert wrong == []

    def test_every_option_event_and_value_is_camel_case(self) -> None:
        wrong = []
        for page in LuaNamesTest.pages():
            header: list[str] = []
            for number, line in MarkdownPage(page).prose():
                shown = LuaNamesTest.shown(page, number)
                for event in LuaNamesTest.EVENT.findall(line):
                    if not LuaNamesTest.CAMEL.match(event):
                        wrong.append(f"{shown}: The event {event!r} is not camelCase.")
                if not line.startswith("|"):
                    header = []
                    continue
                cells = MarkdownPage.cells(line)
                if not header:
                    header = cells
                    continue
                if set(cells[0]) <= {"-", " ", ":"}:
                    continue
                for value in LuaNamesTest.VALUE.findall(line):
                    if not LuaNamesTest.CAMEL.match(value):
                        wrong.append(f"{shown}: The value {value!r} is not camelCase.")
                if header[0] in LuaNamesTest.OPTION_TABLES:
                    for option in re.findall(r"`([^`]+)`", cells[0]):
                        if not LuaNamesTest.OPTION.match(option):
                            wrong.append(f"{shown}: The option {option!r} is not camelCase.")
        assert wrong == []
