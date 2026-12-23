import re

from haylen.core.repository import Repository
from tests.support.script_scope import ScriptScope


class ScriptScopeTest:
    """The two sides of the web runtime meet through declared objects: the page side alone writes the API of `Module.haylen`, and the engine side only reads the options that the page sets there."""

    RUNTIME = Repository.ROOT / "engine" / "platform" / "web" / "haylen-runtime.js"
    WRITES_PAGE_OBJECT = re.compile(r"\b(?:Module\.haylen|this\.options|options)(?:\.\w+)+\s*=[^=]")

    def test_the_engine_side_writes_nothing_of_the_object_of_the_page(self):
        text = ScriptScope.stripped(ScriptScopeTest.RUNTIME.read_text(encoding="utf-8"))
        assert ScriptScopeTest.WRITES_PAGE_OBJECT.findall(text) == []
