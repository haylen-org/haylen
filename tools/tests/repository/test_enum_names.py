from tests.support.engine_sources import EngineSources
from tests.support.enum_tables import EnumTables


class EnumNamesTest:
    """Every enum names its values in one `core::EnumNames` specialization, where every value has a name, which is the value with a lowercase first letter and a lowercase dimension at its end, such as `physics2d` of `Physics2D`."""

    def test_every_name_is_its_value_and_every_value_has_one(self):
        problems = []
        named = 0
        for name, text in EngineSources.read().items():
            for enum, entries in EnumTables.specializations(text):
                named += 1
                values = EnumTables.enum_values(text, enum)
                problems += [f"{name}: the names of {enum} {problem}." for problem in EnumTables.name_problems(enum, entries, values)]
        assert named > 0, "The scan finds no table of the names of an enum."
        assert problems == []
