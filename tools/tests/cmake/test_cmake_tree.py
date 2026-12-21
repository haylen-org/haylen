from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.host import Host
from tests.support.recorded_commands import RecordedCommands


class CMakeTreeTest:
    """The Microsoft compiler of a Windows machine writes its messages in English in every tree, whatever the language of its installation, so the prefix of the headers that Ninja reads the dependencies of each object from is the one that the configure of the tree detected."""

    def test_the_tools_of_a_tree_on_windows_run_with_the_messages_of_the_compiler_in_english(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "windows"))
        recorded = RecordedCommands(tmp_path, {"PATH": "tools"})
        tree = CMakeTree(recorded.context, tmp_path / "tree")

        tree.configure(["cmake", "-B", tree.folder], {"PATH": "tools", "CC": "cl"})
        tree.build(["app"], "Debug")
        tree.install("app", tmp_path / "installed", "Debug")
        assert recorded.options == [{"env": {"PATH": "tools", "CC": "cl", "VSLANG": "1033"}}, {"env": {"PATH": "tools", "VSLANG": "1033"}}, {"env": {"PATH": "tools", "VSLANG": "1033"}}]

    def test_the_tools_of_a_tree_on_other_systems_run_with_the_environment_of_the_command(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        recorded = RecordedCommands(tmp_path, {"PATH": "tools"})
        tree = CMakeTree(recorded.context, tmp_path / "tree")

        tree.configure(["cmake", "-B", tree.folder])
        tree.build(["app"], "Debug")
        assert recorded.options == [{"env": None}, {"env": None}]
