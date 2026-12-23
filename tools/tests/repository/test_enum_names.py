from pathlib import Path

from tests.support.engine_sources import EngineSources
from tests.support.enum_tables import EnumTables


class EnumNamesTest:
    """Every enum names its values in one `core::EnumNames` specialization, which derives `core::EnumTable` and sits in the header that declares the enum, and every name is its value with a lowercase first letter and a lowercase dimension at its end, such as `physics2d` of `Physics2D`. The names that a file format of others gives the values, such as the draw orders of Tiled, live in a class of their own that derives `core::EnumTable`."""

    def test_every_specialization_lives_with_its_enum(self):
        problems = []
        for name, text in EngineSources.read().items():
            for enum, _ in EnumTables.specializations(text):
                if not EnumTables.declares(text, enum):
                    problems.append(f"{name} names the values of {enum}, whose names belong in the header that declares it.")
        assert problems == []

    def test_every_specialization_derives_the_one_lookup(self):
        problems = []
        for name, text in EngineSources.read().items():
            shaped = len(EnumTables.specializations(text))
            if len(EnumTables.ANY_SPECIALIZATION.findall(text)) != shaped:
                problems.append(f'{name} specializes the names of an enum without deriving "core::EnumTable".')
        assert problems == []

    def test_every_name_is_its_value_and_every_value_has_one(self):
        problems = []
        for name, text in EngineSources.read().items():
            for enum, entries in EnumTables.specializations(text):
                values = EnumTables.enum_values(text, enum)
                problems += [f"{name}: the names of {enum} {problem}." for problem in EnumTables.name_problems(enum, entries, values)]
        assert problems == []

    def test_no_table_of_names_lives_outside_the_one_lookup(self):
        problems = []
        for name, text in EngineSources.read().items():
            if "/tests/" in name or name.endswith("core/EnumTable.hpp"):
                continue
            problems += [f'{name} holds {table} outside a "core::EnumNames" specialization or a class that derives "core::EnumTable".' for table in EnumTables.stray_tables(text)]
        assert problems == []

    def test_no_source_compares_a_text_by_hand_with_the_names_of_its_own_enums(self):
        sources = EngineSources.read()
        headers: dict[str, list[str]] = {}
        for name, text in sources.items():
            if Path(name).suffix in {".hpp", ".h"}:
                headers.setdefault(Path(name).stem, []).append(text)
        problems = []
        for name, text in sources.items():
            if "/tests/" in name or Path(name).suffix not in {".cpp", ".mm"}:
                continue
            tables = [table for source in (text, *headers.get(Path(name).stem, ())) for table in EnumTables.tables(source)]
            problems += [f"{name} {problem}." for problem in EnumTables.hand_compares(text, tables)]
        assert problems == []

    def test_the_scan_finds_what_the_rules_forbid(self):
        source = """
            enum class Mode : std::uint8_t { Fast, Slow, Off = 4 };
            class Shape { static const std::array<std::pair<std::string_view, Kind>, 2> kKindNames; static const std::array<std::string_view, 3> kModeNames; };
            const auto table = {{"box", Shape::Kind::Box}};
            class TiledOrders final : public core::EnumTable<Order, TiledOrders> {
                static constexpr std::array<Entry, 1> kNames{{{"topdown", Value::TopDown}}};
            };
            namespace haylen::core {
            template <> struct EnumNames<haylen::Shape::Mode> : EnumTable<haylen::Shape::Mode> {
                static constexpr std::array<Entry, 3> kNames{{{"fast", Value::Fast}, {"slowly", Value::Slow}, {"fast", Value::Fast}}};
            };
            } // namespace haylen::core
        """
        assert EnumTables.stray_tables(source) == ['the name "box" of "Box"', 'a table of "std::pair<std::string_view, Kind>"', 'the table "kModeNames"']
        [(enum, entries)] = EnumTables.specializations(source)
        assert enum == "haylen::Shape::Mode"
        assert EnumTables.name_problems(enum, entries, EnumTables.enum_values(source, enum)) == ['names "Slow" as "slowly" instead of "slow"', 'names "Fast" twice', 'gives no name to "Off"']
        compares = 'if (mode == "fast" || mode == "slowly" || other == "fast") {}'
        assert EnumTables.hand_compares(compares, EnumTables.tables(source)) == ['compares "mode" by hand with the names fast, slowly of haylen::Shape::Mode']
