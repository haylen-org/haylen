"""Writes the forms of numbers, dates and lists of every language of modern coverage of the Unicode CLDR into `engine/data/cldr-locales.json`, which the formatter of the headless platform reads, since that platform has no formatter of a system, and the plural rules of every language of the CLDR into `engine/data/plural-rules.json`, which the engine reads on every platform. The license of the CLDR, which every app that carries this data shows, goes beside them into `engine/data/cldr-license.txt`.

The tool downloads the pinned release of the JSON of the CLDR into `.tools/cldr`, checked against its SHA-256, and keeps of each locale what the formatter writes: the digits, marks and patterns of its default numbering system with its short compact forms and the symbols of the currencies that are not their code, the patterns of the dates and times of the Gregorian calendar with the names of its months, days, periods and eras, the day that starts its weeks, which the region of the locale or of its likely subtags settles, and its patterns of lists. Tags that name a locale through another, such as `en-US` for `en` and `zh-TW` for `zh-Hant-TW`, are aliases. It fails on a pattern that holds a field the formatter does not write, so the data and the formatter never disagree. The languages that share their plural rules share one entry, and a language without an entry takes the rules of its tag without the last subtag, down to no rules at all, where every count is `other`. Run it with `uv run python -m haylen_art.cldr_tables` to write the files, and with `--check` to build them again and fail when one differs from the file of the repository.
"""

import json
import os
import re
import sys
import zipfile
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.toolchains.download import Download


class CldrTables:
    """The download of the CLDR and the tables of its locales."""

    VERSION = "49.0.0"
    URL = f"https://github.com/unicode-org/cldr-json/releases/download/{VERSION}/cldr-{VERSION}-json-full.zip"
    SHA256 = "3b1f5d684d29c541d3acf91fe834b3fe36ae0f34775e3ee50e93558bf14ca174"
    PATH = Repository.ENGINE / "data" / "cldr-locales.json"
    PLURALS_PATH = Repository.ENGINE / "data" / "plural-rules.json"
    LICENSE_PATH = Repository.ENGINE / "data" / "cldr-license.txt"
    # The fields of the patterns of dates and times that the formatter of the headless platform writes.
    DATE_FIELDS = frozenset(
        {"G", "y", "yy", "M", "MM", "MMM", "MMMM", "L", "LL", "LLL", "LLLL", "d", "dd", "E", "EE", "EEE", "EEEE", "c", "cc", "ccc", "cccc", "a", "B", "h", "hh", "H", "HH", "m", "mm"}
    )
    # The rule of the space between a currency and its digits that the formatter applies, a space where the symbol ends in a character that is no symbol and no space.
    SPACING: ClassVar[dict[str, str]] = {"currencyMatch": "[[:^S:]&[:^Z:]]", "surroundingMatch": "[:digit:]", "insertBetween": "\u00a0"}
    WEEKDAYS = ("sun", "mon", "tue", "wed", "thu", "fri", "sat")
    STYLES = ("short", "medium", "long", "full")
    # The conditions that the engine reads: relations of the operands `n`, `i`, `v`, `f`, `t` and `e`, joined by `and` and `or`.
    RELATION = r"[nivfte]( % [1-9]\d*)? !?= \d+(\.\.\d+)?(,\d+(\.\.\d+)?)*"
    CONDITION = re.compile(f"{RELATION}( (and|or) {RELATION})*")

    @staticmethod
    def archive() -> zipfile.ZipFile:
        target = Repository.TOOLS / "cldr" / CldrTables.VERSION / f"cldr-{CldrTables.VERSION}-json-full.zip"
        if not target.exists():
            terminal = Terminal(sys.stdout, sys.stderr, os.environ, Repository.LOGS / "cldr-tables.log")
            Download.file(CldrTables.URL, target, CldrTables.SHA256, terminal)
        return zipfile.ZipFile(target)

    @staticmethod
    def read(package: zipfile.ZipFile, name: str) -> dict:
        return json.loads(package.read(name))

    @staticmethod
    def fields(pattern: str) -> list[str]:
        unquoted = re.sub(r"'[^']*'", "", pattern)
        return [match.group(0) for match in re.finditer(r"([A-Za-z])\1*", unquoted)]

    @staticmethod
    def check_pattern(locale: str, pattern: str) -> None:
        unknown = [field for field in CldrTables.fields(pattern) if field not in CldrTables.DATE_FIELDS]
        if unknown:
            raise BuildError(f'The pattern "{pattern}" of the locale "{locale}" holds the fields {unknown}, which the formatter of the CLDR does not write.')

    @staticmethod
    def region(locale: str, likely: dict) -> str:
        for subtag in reversed(locale.split("-")[1:]):
            if re.fullmatch(r"[A-Z]{2}|\d{3}", subtag):
                return subtag
        while locale:
            if locale in likely:
                return likely[locale].split("-")[-1]
            locale = locale.rpartition("-")[0]
        return "001"

    @staticmethod
    def ordered(names: dict, keys: tuple) -> list[str]:
        return [names[key] for key in keys]

    @staticmethod
    def numbers(package: zipfile.ZipFile, locale: str, digits: dict) -> dict:
        data = CldrTables.read(package, f"cldr-numbers-full/main/{locale}/numbers.json")["main"][locale]["numbers"]
        system = data["defaultNumberingSystem"]
        symbols = data[f"symbols-numberSystem-{system}"]
        currency = data[f"currencyFormats-numberSystem-{system}"]
        spacing = currency["currencySpacing"]
        if spacing["beforeCurrency"] != CldrTables.SPACING or spacing["afterCurrency"] != CldrTables.SPACING:
            raise BuildError(f'The locale "{locale}" spaces its currencies by a rule that the formatter of the CLDR does not apply.')
        compact = {}
        for key, pattern in data[f"decimalFormats-numberSystem-{system}"]["short"]["decimalFormat"].items():
            if "-alt-" in key:
                continue
            power, _, count = key.partition("-count-")
            compact.setdefault(power, {})[count] = pattern
        return {
            "digits": digits[system]["_digits"],
            "decimalMark": symbols["decimal"],
            "groupMark": symbols["group"],
            "percentSign": symbols["percentSign"],
            "minusSign": symbols["minusSign"],
            "minimumGroupingDigits": int(data["minimumGroupingDigits"]),
            "decimal": data[f"decimalFormats-numberSystem-{system}"]["standard"],
            "percent": data[f"percentFormats-numberSystem-{system}"]["standard"],
            "currency": currency["standard"],
            "compact": compact,
        }

    @staticmethod
    def currencies(package: zipfile.ZipFile, locale: str) -> dict:
        data = CldrTables.read(package, f"cldr-numbers-full/main/{locale}/currencies.json")["main"][locale]["numbers"]["currencies"]
        return {code: entry["symbol"] for code, entry in sorted(data.items()) if entry.get("symbol", code) != code}

    @staticmethod
    def dates(package: zipfile.ZipFile, locale: str) -> dict:
        calendar = CldrTables.read(package, f"cldr-dates-full/main/{locale}/ca-gregorian.json")["main"][locale]["dates"]["calendars"]["gregorian"]
        months = calendar["months"]
        days = calendar["days"]
        month_keys = tuple(str(month) for month in range(1, 13))
        available = calendar["dateTimeFormats"]["availableFormats"]
        patterns = [*(calendar["dateFormats"][style] for style in CldrTables.STYLES), available["yMMMM"]]
        time = calendar["timeFormats"]["short"]
        joins = [*(calendar["dateTimeFormats"][style] for style in CldrTables.STYLES), calendar["dateTimeFormats"]["long"]]
        for pattern in [*patterns, time]:
            CldrTables.check_pattern(locale, pattern)
        return {
            "dates": patterns,
            "time": time,
            "dateTimes": joins,
            "months": CldrTables.ordered(months["format"]["wide"], month_keys),
            "shortMonths": CldrTables.ordered(months["format"]["abbreviated"], month_keys),
            "standaloneMonths": CldrTables.ordered(months["stand-alone"]["wide"], month_keys),
            "standaloneShortMonths": CldrTables.ordered(months["stand-alone"]["abbreviated"], month_keys),
            "days": CldrTables.ordered(days["format"]["wide"], CldrTables.WEEKDAYS),
            "shortDays": CldrTables.ordered(days["format"]["abbreviated"], CldrTables.WEEKDAYS),
            "standaloneDays": CldrTables.ordered(days["stand-alone"]["wide"], CldrTables.WEEKDAYS),
            "standaloneShortDays": CldrTables.ordered(days["stand-alone"]["abbreviated"], CldrTables.WEEKDAYS),
            "am": calendar["dayPeriods"]["format"]["abbreviated"]["am"],
            "pm": calendar["dayPeriods"]["format"]["abbreviated"]["pm"],
            "eras": [calendar["eras"]["eraAbbr"]["0"], calendar["eras"]["eraAbbr"]["1"]],
        }

    @staticmethod
    def periods(package: zipfile.ZipFile, locale: str, rules: dict) -> list[dict]:
        """The periods of the day that the field `B` names, each from its first minute to the minute before the next, as the rules of the language of the locale give them."""
        calendar = CldrTables.read(package, f"cldr-dates-full/main/{locale}/ca-gregorian.json")["main"][locale]["dates"]["calendars"]["gregorian"]
        names = calendar["dayPeriods"]["format"]["abbreviated"]
        language = locale
        while language not in rules:
            language = language.rpartition("-")[0]
        periods = []
        for name, rule in sorted(rules[language].items()):
            if "_from" not in rule:
                continue
            start = [int(part) for part in rule["_from"].split(":")]
            end = [int(part) for part in rule["_before"].split(":")]
            periods.append({"from": start[0] * 60 + start[1], "before": end[0] * 60 + end[1], "name": names[name]})
        return sorted(periods, key=lambda period: period["from"])

    @staticmethod
    def lists(package: zipfile.ZipFile, locale: str) -> dict:
        patterns = CldrTables.read(package, f"cldr-misc-full/main/{locale}/listPatterns.json")["main"][locale]["listPatterns"]
        keys = ("2", "start", "middle", "end")
        return {"and": [patterns["listPattern-type-standard"][key] for key in keys], "or": [patterns["listPattern-type-or"][key] for key in keys]}

    @staticmethod
    def aliases(locales: list[str], defaults: list[str], likely: dict) -> dict:
        aliases = {}
        for locale in defaults:
            parent = locale.rpartition("-")[0]
            if locale not in locales and parent in locales:
                aliases[locale] = parent
        # A tag of a language and a region whose likely script is not the script of the language alone, such as `zh-TW`, names the locale of that script.
        for tag, full in sorted(likely.items()):
            parts = tag.split("-")
            if len(parts) != 2 or tag in locales or not re.fullmatch(r"[A-Z]{2}", parts[1]) or parts[0] not in likely:
                continue
            script = full.split("-")[1]
            if script == likely[parts[0]].split("-")[1]:
                continue
            for target in (f"{parts[0]}-{script}-{parts[1]}", f"{parts[0]}-{script}"):
                if target in locales:
                    aliases[tag] = target
                    break
        return dict(sorted(aliases.items()))

    @staticmethod
    def inherit(entries: dict, parents: dict) -> dict:
        """Keeps of each locale whose parent the table holds only the forms that differ from those of its parent, under the key `parent`, so the regions of a language share its forms."""
        kept = {}
        for locale, entry in entries.items():
            parent = parents.get(locale, locale.rpartition("-")[0])
            if parent not in entries:
                kept[locale] = entry
                continue
            differences = {key: value for key, value in entry.items() if entries[parent].get(key) != value}
            kept[locale] = {"parent": parent, **differences}
        return kept

    @staticmethod
    def conditions(language: str, rules: dict) -> dict:
        """The condition of each plural category of a language besides `other`, without the samples that follow it."""
        conditions = {}
        for key, rule in rules.items():
            category = key.removeprefix("pluralRule-count-")
            if category == "other":
                continue
            condition = rule.partition("@")[0].strip()
            if not CldrTables.CONDITION.fullmatch(condition):
                raise BuildError(f'The plural rule "{condition}" of the language "{language}" has a form that the engine does not read.')
            conditions[category] = condition
        return conditions

    @staticmethod
    def plurals(package: zipfile.ZipFile, name: str, kind: str) -> list[dict]:
        rules = CldrTables.read(package, f"cldr-core/supplemental/{name}.json")["supplemental"][f"plurals-type-{kind}"]
        languages = {language: CldrTables.conditions(language, entry) for language, entry in sorted(rules.items())}
        shared = {}
        for language, conditions in languages.items():
            if conditions != languages.get(language.rpartition("-")[0], {}):
                shared.setdefault(json.dumps(conditions), []).append(language)
        return [{"languages": names, "rules": json.loads(conditions)} for conditions, names in shared.items()]

    @staticmethod
    def build_plurals(package: zipfile.ZipFile) -> str:
        parts = [f'  "version": {json.dumps(CldrTables.VERSION)}']
        for name, kind in (("plurals", "cardinal"), ("ordinals", "ordinal")):
            entries = ",\n".join(f"    {json.dumps(entry)}" for entry in CldrTables.plurals(package, name, kind))
            parts.append(f'  "{kind}": [\n{entries}\n  ]')
        return "{\n" + ",\n".join(parts) + "\n}\n"

    @staticmethod
    def build_locales(package: zipfile.ZipFile) -> str:
        coverage = CldrTables.read(package, "cldr-core/coverageLevels.json")["effectiveCoverageLevels"]
        supplemental = "cldr-core/supplemental"
        likely = CldrTables.read(package, f"{supplemental}/likelySubtags.json")["supplemental"]["likelySubtags"]
        first_days = CldrTables.read(package, f"{supplemental}/weekData.json")["supplemental"]["weekData"]["firstDay"]
        digits = CldrTables.read(package, f"{supplemental}/numberingSystems.json")["supplemental"]["numberingSystems"]
        fractions = CldrTables.read(package, f"{supplemental}/currencyData.json")["supplemental"]["currencyData"]["fractions"]
        rules = CldrTables.read(package, f"{supplemental}/dayPeriods.json")["supplemental"]["dayPeriodRuleSet"]
        defaults = CldrTables.read(package, "cldr-core/defaultContent.json")["defaultContent"]
        parents = CldrTables.read(package, f"{supplemental}/parentLocales.json")["supplemental"]["parentLocales"]["parentLocale"]
        locales = sorted(locale for locale, level in coverage.items() if level == "modern")
        entries = {}
        for locale in locales:
            entry = CldrTables.numbers(package, locale, digits)
            entry["currencies"] = CldrTables.currencies(package, locale)
            entry.update(CldrTables.dates(package, locale))
            if any("B" in CldrTables.fields(pattern) for pattern in [*entry["dates"], entry["time"]]):
                entry["periods"] = CldrTables.periods(package, locale, rules)
            region = CldrTables.region(locale, likely)
            entry["firstDay"] = CldrTables.WEEKDAYS.index(first_days.get(region, first_days["001"]))
            entry["lists"] = CldrTables.lists(package, locale)
            entries[locale] = entry
        currency_digits = {code: int(fraction["_digits"]) for code, fraction in sorted(fractions.items()) if code != "DEFAULT" and fraction["_digits"] != fractions["DEFAULT"]["_digits"]}
        lines = [f"  {json.dumps(locale)}: {json.dumps(entry, ensure_ascii=False)}" for locale, entry in CldrTables.inherit(entries, parents).items()]
        header = {"version": CldrTables.VERSION, "aliases": CldrTables.aliases(locales, defaults, likely), "currencyDigits": currency_digits}
        head = ",\n".join(f"  {json.dumps(key)}: {json.dumps(value, ensure_ascii=False)}" for key, value in header.items())
        return "{\n" + head + ',\n  "locales": {\n' + ",\n".join(f"  {line}" for line in lines) + "\n  }\n}\n"

    @staticmethod
    def license(package: zipfile.ZipFile) -> str:
        return package.read("LICENSE").decode("utf-8").replace("\r\n", "\n")

    @staticmethod
    def main() -> None:
        try:
            with CldrTables.archive() as package:
                tables = {CldrTables.PATH: CldrTables.build_locales(package), CldrTables.PLURALS_PATH: CldrTables.build_plurals(package), CldrTables.LICENSE_PATH: CldrTables.license(package)}
        except BuildError as error:
            print(error.message)
            sys.exit(1)
        checks = sys.argv[1:] == ["--check"]
        for path, text in tables.items():
            shown = path.relative_to(Repository.ROOT)
            if not checks:
                path.write_text(text, encoding="utf-8")
                print(f"Wrote `{shown}` from the CLDR {CldrTables.VERSION}.")
            elif not path.exists() or path.read_text(encoding="utf-8") != text:
                print(f"The file `{shown}` differs from what `haylen_art.cldr_tables` builds from the CLDR {CldrTables.VERSION}, so run it again.")
                sys.exit(1)
            else:
                print(f"The file `{shown}` is the one the tool builds.")


if __name__ == "__main__":
    CldrTables.main()
