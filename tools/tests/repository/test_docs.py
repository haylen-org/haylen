import re
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.markdown_page import MarkdownPage
from tests.support.tracked_files import TrackedFiles


class DocsTest:
    """The documentation is one tree that a reader walks from the main page: every relative link reaches its page and heading, the indexes reach every page, every row of a table has as many cells as its header, every Lua module has its reference page in both indexes, and the guide for an AI names pages that exist and every recipe."""

    DOCS = Repository.ROOT / "docs"
    PRELOAD = re.compile(r'\bBinding::preload\(\s*\w+\s*,\s*"(haylen(?:\.\w+)?)"')

    @staticmethod
    def page_of(module: str) -> str:
        """The reference page of a Lua module, named in dashes, such as `hot-reload.md` for `haylen.hotReload`."""
        name = module.removeprefix("haylen.") if module != "haylen" else "haylen"
        return re.sub(r"(?<!^)([A-Z])", r"-\1", name).lower() + ".md"

    @staticmethod
    def listed(index: Path, block: Path) -> set[str]:
        """The pages of a block that the tables of an index link."""
        found = set()
        for _, rows in MarkdownPage(index).tables():
            for row in rows:
                found |= {(index.parent / target).resolve().name for target in MarkdownPage.row_links(row) if (index.parent / target).resolve().parent == block.resolve()}
        return found

    @staticmethod
    def pages(*patterns: str) -> list[Path]:
        return [Repository.ROOT / name for name in TrackedFiles.names(*(patterns or ("*.md",)))]

    @staticmethod
    def shown(path: Path) -> str:
        return path.relative_to(Repository.ROOT).as_posix()

    def test_relative_links_reach_their_pages_and_headings(self):
        anchors: dict[Path, set[str]] = {}
        wrong = []
        for path in DocsTest.pages():
            for number, _, target in MarkdownPage(path).links():
                if re.match(r"^[a-z]+:", target):
                    continue
                file, _, anchor = target.partition("#")
                destination = (path.parent / file).resolve() if file else path.resolve()
                where = f"{DocsTest.shown(path)}:{number}: {target}"
                if not destination.exists():
                    wrong.append(f"{where} names no file")
                    continue
                if not anchor or destination.suffix != ".md":
                    continue
                if destination not in anchors:
                    anchors[destination] = MarkdownPage(destination).anchors()
                if anchor not in anchors[destination]:
                    wrong.append(f"{where} names no heading")
        assert wrong == []

    def test_every_page_of_the_documentation_is_reached_from_the_index_through_its_block(self):
        index = MarkdownPage(DocsTest.DOCS / "README.md")
        blocks = {(DocsTest.DOCS / target).resolve() for _, rows in index.tables() for row in rows for target in MarkdownPage.row_links(row)}
        assert blocks == {path.resolve() for path in DocsTest.DOCS.glob("*/README.md")}

        reached = set()
        for block in DocsTest.DOCS.glob("*/README.md"):
            reached |= {(block.parent / target).resolve() for _, rows in MarkdownPage(block).tables() for row in rows for target in MarkdownPage.row_links(row)}
        pages = {path.resolve() for path in DocsTest.DOCS.rglob("*.md") if path.name != "README.md"}
        assert sorted(DocsTest.shown(path) for path in pages - reached) == []
        assert sorted(path.relative_to(DocsTest.DOCS).as_posix() for path in DocsTest.DOCS.rglob("*.md") if path.parent.parent != DocsTest.DOCS and path.parent != DocsTest.DOCS) == []

    def test_the_guide_for_an_ai_names_pages_that_exist(self):
        # The guide `docs/llms.txt` travels to every SDK, so it names each page by its path under `docs/` instead of a link.
        named = set(re.findall(r"(?<![\w/.])(?:[\w-]+/)*[\w-]+\.md\b", (DocsTest.DOCS / "llms.txt").read_text(encoding="utf-8")))
        assert named
        assert sorted(name for name in named if not (DocsTest.DOCS / name).is_file()) == []
        assert sorted(path.name for path in (DocsTest.DOCS / "recipes").glob("*.md") if path.name != "README.md" and f"recipes/{path.name}" not in named) == []

    def test_every_row_of_a_table_has_as_many_cells_as_its_header(self):
        wrong = [f"{DocsTest.shown(path)}, {section}: {row}" for path in DocsTest.pages() for section, row in MarkdownPage(path).uneven_rows()]
        assert wrong == []

    def test_every_lua_module_has_its_reference_page_listed_in_both_indexes(self):
        # The page of a module takes its name in dashes, such as `hot-reload.md` for `haylen.hotReload`, and the module `haylen` itself is `haylen.md`.
        modules = set()
        for name in TrackedFiles.names("engine/lua"):
            if name.endswith(".cpp"):
                modules.update(DocsTest.PRELOAD.findall((Repository.ROOT / name).read_text(encoding="utf-8")))
        assert modules
        pages = {DocsTest.page_of(module) for module in modules}
        reference = DocsTest.DOCS / "lua-api"
        assert sorted(pages) == sorted(path.name for path in reference.glob("*.md") if path.name != "README.md")
        in_reference = DocsTest.listed(reference / "README.md", reference)
        in_blocks = set().union(*(DocsTest.listed(index, reference) for index in DocsTest.DOCS.glob("*/README.md") if index.parent != reference))
        assert sorted(pages - in_reference) == []
        assert sorted(pages - in_blocks) == []

    def test_no_type_that_remove_ends_also_removes_a_part_with_it(self):
        # An empty value would end the whole object instead of the part, as `docs/tools/api-policy.md` says.
        both = []
        for path in (DocsTest.DOCS / "lua-api").glob("*.md"):
            removes = re.findall(r"^#+ (\w+):remove\((.*)\)$", path.read_text(encoding="utf-8"), re.MULTILINE)
            whole = {name for name, value in removes if not value}
            both += [f"{DocsTest.shown(path)}: {name}:remove({value})" for name, value in removes if value and name in whole]
        assert both == []
