import re

from tests.support.engine_sources import EngineSources


class OptionsReaderTest:
    """Bindings read the fields of option tables through `lua::Options`, which checks the names of the table before it reads, so `Table::readField` stays the private step of that reader and no binding reads an option whose name nothing checked."""

    READ = re.compile(r"\bTable::readField\s*\(")
    OWNERS = ("engine/lua/include/haylen/lua/Table.hpp", "engine/lua/include/haylen/lua/Options.hpp")

    @staticmethod
    def reads() -> list[str]:
        found = []
        for path, text in EngineSources.read().items():
            if path in OptionsReaderTest.OWNERS:
                continue

            for number, line in enumerate(text.splitlines(), start=1):
                if OptionsReaderTest.READ.search(line):
                    found.append(f"{path}:{number}")
        return found

    def test_finds_the_read_of_the_options_reader(self):
        text = EngineSources.read()["engine/lua/include/haylen/lua/Options.hpp"]
        assert OptionsReaderTest.READ.search(text)

    def test_bindings_read_options_through_the_reader(self):
        reads = OptionsReaderTest.reads()
        assert reads == [], f'These sources read a field of a table with "Table::readField". Read it through "lua::Options", which checks the names of the table first: {sorted(reads)}.'
