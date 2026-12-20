import re

from haylen.core.repository import Repository
from haylen.model.graphics_api import GraphicsApi


class GraphicsApiNamesTest:
    # A row of the table of the names of the graphics APIs that every device of the engine names its API with.
    ROW = re.compile(r'\{"(\w+)", Value::\w+\}')

    def test_the_tests_take_every_graphics_api_of_the_engine(self):
        source = (Repository.ENGINE / "include" / "haylen" / "gpu" / "Device.hpp").read_text(encoding="utf-8")
        table = source[source.index("EnumNames<haylen::gpu::Device::Api>") :]
        names = GraphicsApiNamesTest.ROW.findall(table[: table.index("}};")])
        assert sorted(GraphicsApi.NAMES) == sorted(name for name in names if name not in ("none", "port"))
