import re

from tests.support.engine_sources import EngineSources


class LocaleTablesTest:
    """The names of the months and the days and the marks of the numbers of each language come from the formatter of each platform, through `haylen.localization.Formatter`, or from the data of the CLDR that `haylen_art.cldr_tables` writes, so no source of the localization of the engine keeps a table of them by hand."""

    LOCALIZATION = ("engine/src/localization/", "engine/include/haylen/localization/")

    # A text that is the English name of a month or a day, whole or abbreviated, as a table of names holds it.
    NAME = re.compile(
        r'"(?:January|February|March|April|May|June|July|August|September|October|November|December|Sunday|Monday|Tuesday|Wednesday|Thursday|Friday|Saturday|Jan|Feb|Mar|Apr|Jun|Jul|Aug|Sep|Oct|Nov|Dec|Sun|Mon|Tue|Wed|Thu|Fri|Sat)"'
    )

    # A mark of a number or a list that a table gives a language, by the name of its field or next to the tag of the language.
    SEPARATOR = re.compile(r'\b(?:decimal|group|separator|listSeparator|decimalMark|groupMark)\w*\s*[=:]\s*"|\{\s*"[a-z]{2,3}(?:-[A-Za-z0-9]{2,8})*"\s*,\s*"[^"\w]{1,3}"')

    @staticmethod
    def tables(sources: dict[str, str]) -> list[str]:
        """The places of the localization of the engine that hold a name of a month or a day or a mark of a language."""
        found = []
        for name, text in sources.items():
            if not name.startswith(LocaleTablesTest.LOCALIZATION):
                continue
            if LocaleTablesTest.NAME.search(text):
                found.append(f"{name} names a month or a day")
            if LocaleTablesTest.SEPARATOR.search(text):
                found.append(f"{name} gives a language a mark")
        return sorted(found)

    def test_the_localization_keeps_no_table_of_names_or_marks(self):
        tables = LocaleTablesTest.tables(EngineSources.read())
        assert tables == [], f"These sources keep names or marks of languages by hand. Ask the formatter of the platform through haylen.localization.Formatter instead: {tables}."

    def test_the_rule_finds_the_tables(self):
        sources = {
            "engine/src/localization/Names.cpp": '.months = {"January", "February"},\n.decimal = ".",\n',
            "engine/src/localization/Marks.cpp": 'const std::map<std::string, std::string> kGroups{{"de", "."}, {"fr", "\\u202F"}};\n',
            "engine/src/runtime/cldr/Locale.hpp": 'std::string decimalMark = ".";\n',
            "engine/src/localization/PluralRules.cpp": 'if (base == "ru") {\n',
        }
        assert LocaleTablesTest.tables(sources) == [
            "engine/src/localization/Marks.cpp gives a language a mark",
            "engine/src/localization/Names.cpp gives a language a mark",
            "engine/src/localization/Names.cpp names a month or a day",
        ]
