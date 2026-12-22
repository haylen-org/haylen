import json

from haylen_art.cldr_tables import CldrTables


class CldrTablesTest:
    """The data of the CLDR that the engine embeds comes from the release that the tool pins, and every pattern of a date or a time in it holds only the fields that the formatter of the CLDR writes."""

    def test_the_data_comes_from_the_pinned_release(self):
        data = json.loads(CldrTables.PATH.read_text(encoding="utf-8"))
        assert data["version"] == CldrTables.VERSION

    def test_every_pattern_holds_only_fields_that_the_formatter_writes(self):
        data = json.loads(CldrTables.PATH.read_text(encoding="utf-8"))
        unknown = []
        for locale, entry in data["locales"].items():
            patterns = [*entry.get("dates", []), *([entry["time"]] if "time" in entry else [])]
            unknown.extend(f"{locale}: {pattern}" for pattern in patterns if any(field not in CldrTables.DATE_FIELDS for field in CldrTables.fields(pattern)))
        assert unknown == []
