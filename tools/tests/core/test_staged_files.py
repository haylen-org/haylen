import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.staged_files import StagedFiles


class StagedFilesTest:
    """The files that a step writes aside before it puts them in place."""

    def test_a_step_that_stops_leaves_the_file_before_it_and_nothing_of_its_own(self, tmp_path):
        results = tmp_path / "results"
        StagedFiles.write(results / "maps" / "island.json", "whole", results)
        with pytest.raises(BuildError), StagedFiles.folder(results) as staged:
            assert staged.parent == tmp_path
            (staged / "island.json").write_text("hal", encoding="utf-8")
            assert (results / "maps" / "island.json").read_text(encoding="utf-8") == "whole"
            raise BuildError("The step stopped.")

        assert (results / "maps" / "island.json").read_text(encoding="utf-8") == "whole"
        assert sorted(path.name for path in tmp_path.rglob("*")) == ["island.json", "maps", "results"]

    def test_a_file_that_another_program_holds_names_itself(self, tmp_path, monkeypatch):
        staged = tmp_path / "new.json"
        staged.write_text("new", encoding="utf-8")
        monkeypatch.setattr(type(staged), "replace", StagedFilesTest.refuse)
        with pytest.raises(BuildError, match=r"island\.json` could not be written, since another program holds it"):
            StagedFiles.place(staged, tmp_path / "island.json")

    @staticmethod
    def refuse(*arguments: object) -> None:
        raise PermissionError("The file is in use.")
