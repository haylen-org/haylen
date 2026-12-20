import re
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.markdown_page import MarkdownPage


class AsyncFunctionsTest:
    """The reference of the Lua API names every function that returns a promise with the suffix `Async`, and every such function takes the options `owner` and `cancel`, which its section of the reference describes or reaches through a link to the section that does."""

    REFERENCE = Repository.ROOT / "docs" / "lua-api"
    # The heading of a function or a method of the reference, such as `### storage.readTextAsync(path, options)`.
    FUNCTION = re.compile(r"^(#{2,4}) ([A-Za-z_][\w.:]*)\(.*\)$")
    # The first sentence of a section that says the function hands back a promise.
    PROMISE = re.compile(r"\breturns (?:a|its|the) (?:Varn )?promise\b", re.IGNORECASE)
    # Functions that the reference holds, so a reader that finds no section fails instead of passing on nothing.
    KNOWN = frozenset({"assets.loadAsync", "bridge.callAsync", "storage.readTextAsync", "timer.waitAsync"})

    @staticmethod
    def sections(page: Path) -> dict[str, tuple[str, str]]:
        """The sections of the page by their anchors, each with the heading and the text up to the next heading of its level or above."""
        lines = [line for _, line in MarkdownPage(page).prose()]
        anchors = sorted(MarkdownPage(page).anchors())
        found: dict[str, tuple[str, str]] = {}
        for index, line in enumerate(lines):
            heading = re.match(r"^(#{2,6}) (.+)$", line)
            if not heading:
                continue
            level = len(heading.group(1))
            body: list[str] = []
            for following in lines[index + 1 :]:
                next_heading = re.match(r"^(#+) ", following)
                if next_heading and len(next_heading.group(1)) <= level:
                    break
                body.append(following)
            slug = re.sub(r"[^\w\- ]", "", heading.group(2).strip().lower()).replace(" ", "-")
            if slug in anchors and slug not in found:
                found[slug] = (heading.group(2), "\n".join(body))
        return found

    @staticmethod
    def describes_options(text: str) -> bool:
        return "`owner`" in text and "`cancel`" in text

    @staticmethod
    def linked_sections(page: Path, text: str, pages: dict[Path, dict[str, tuple[str, str]]]) -> list[str]:
        """The text of every section of the reference that a link of the text names."""
        found = []
        for match in MarkdownPage.LINK.finditer(text):
            target, _, anchor = match.group(2).partition("#")
            destination = (page.parent / target).resolve() if target else page
            section = pages.get(destination, {}).get(anchor)
            if anchor and section is not None:
                found.append(section[1])
        return found

    @staticmethod
    def reference() -> dict[Path, dict[str, tuple[str, str]]]:
        return {page.resolve(): AsyncFunctionsTest.sections(page) for page in sorted(AsyncFunctionsTest.REFERENCE.glob("*.md"))}

    def test_every_function_that_returns_a_promise_ends_with_async(self):
        found = []
        promises = set()
        for page, sections in AsyncFunctionsTest.reference().items():
            for heading, text in sections.values():
                function = AsyncFunctionsTest.FUNCTION.match("### " + heading)
                first = next((line for line in text.split("\n") if line.strip()), "")
                if not function or not AsyncFunctionsTest.PROMISE.search(first):
                    continue
                promises.add(function.group(2))
                if not function.group(2).endswith("Async"):
                    found.append(f"{page.name}: {function.group(2)}")
        assert promises >= AsyncFunctionsTest.KNOWN, f"The reference says of none of {sorted(AsyncFunctionsTest.KNOWN - promises)} that it returns a promise."
        assert found == [], f"These functions return a promise, so their names end with Async: {found}."

    def test_every_async_function_takes_an_owner_and_a_cancellation(self):
        pages = AsyncFunctionsTest.reference()
        found = []
        checked = set()
        for page, sections in pages.items():
            for heading, text in sections.values():
                function = AsyncFunctionsTest.FUNCTION.match("### " + heading)
                if not function or not function.group(2).endswith("Async"):
                    continue
                checked.add(function.group(2))
                linked = AsyncFunctionsTest.linked_sections(page, text, pages)
                if not AsyncFunctionsTest.describes_options(text) and not any(AsyncFunctionsTest.describes_options(section) for section in linked):
                    found.append(f"{page.name}: {function.group(2)}")
        assert checked >= AsyncFunctionsTest.KNOWN, f"The reference holds no section of {sorted(AsyncFunctionsTest.KNOWN - checked)}."
        assert found == [], f"The reference of these functions describes no options owner and cancel, in their sections or the sections they link to: {found}."
