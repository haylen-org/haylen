import re

from tests.support.engine_sources import EngineSources


class FontLoadsTest:
    """Only the text plugin, which owns the font library, makes a font from the bytes of a font file: the fonts that the engine embeds, the fonts of the `font` asset type and the fonts of the system. So a font file loads once, through the asset cache or the library, and a name means the same family everywhere."""

    LOAD = re.compile(r"\bTrueTypeFont\s*>\s*\(|\bTrueTypeFont\s+\w+\s*[({]")
    OWNERS = ("engine/src/plugins/TextPlugin.cpp", "engine/src/text/", "engine/include/haylen/text/")
    # The tests and the benchmarks make the fonts that they check and measure.
    OUTSIDE = ("engine/tests/", "engine/lua/tests/", "engine/bench/")

    @staticmethod
    def loads() -> list[str]:
        found = []
        for path, text in EngineSources.read().items():
            if path.startswith(FontLoadsTest.OWNERS + FontLoadsTest.OUTSIDE):
                continue

            for number, line in enumerate(text.splitlines(), start=1):
                if FontLoadsTest.LOAD.search(line):
                    found.append(f"{path}:{number}")
        return found

    def test_finds_the_loads_of_the_text_plugin(self):
        text = EngineSources.read()["engine/src/plugins/TextPlugin.cpp"]
        assert len(FontLoadsTest.LOAD.findall(text)) >= 3

    def test_only_the_text_plugin_loads_font_files(self):
        loads = FontLoadsTest.loads()
        assert loads == [], (
            f'These sources make a font from a font file outside the text plugin, which owns the font library. Load the font as a "font" asset or take it from the font library: {sorted(loads)}.'
        )
