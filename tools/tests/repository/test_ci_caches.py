import importlib.util
import re
import subprocess
from pathlib import Path

import pytest

from haylen.core.repository import Repository


class CiCachesTest:
    """The jobs of CI keep CPM, the source of every dependency and every tool in the bucket under a key of its own pin, so a job downloads from the origin of a dependency only what the bucket lacks."""

    ACTIONS = Repository.ROOT / ".github" / "actions"
    WORKFLOW = Repository.ROOT / ".github" / "workflows" / "ci.yml"
    RESTORE = re.compile(r'bash "\$caches" restore "(?P<key>[^"]+)" (?P<saving>\S+) (?P<paths>.+)$')
    HARFBUZZ = "aaef1c0d6e5f4a3b2c1d0e9f8a7b6c5d4e3f2a10"
    HARFBUZZ_NEXT = "77b1e2d3c4b5a6978877665544332211ffeeddcc"
    SDL = "1b01ffc455d944b7"

    class Bucket:
        """A bucket in memory that records the keys that the jobs create and, as the bucket of the compiler cache does, refuses to replace a key it holds. The keys of "hidden" stay out of its listings, as a key that another job stores after a job listed the bucket."""

        def __init__(self) -> None:
            self.objects: dict[str, tuple[bytes, str]] = {}
            self.uploads: list[str] = []
            self.hidden: set[str] = set()

        def list(self, prefix: str) -> dict[str, str]:
            return {key: stored for key, (_, stored) in self.objects.items() if key.startswith(prefix) and key not in self.hidden}

        def download(self, key: str, path: Path) -> None:
            path.write_bytes(self.objects[key][0])

        def create(self, path: Path, key: str) -> bool:
            if key in self.objects:
                return False
            self.uploads.append(key)
            self.objects[key] = (path.read_bytes(), f"2026-11-30T00:00:{len(self.uploads):02d}+00:00")
            return True

    @staticmethod
    def sources_class() -> type:
        specification = importlib.util.spec_from_file_location("sources", CiCachesTest.ACTIONS / "caches" / "sources.py")
        assert specification is not None
        assert specification.loader is not None
        module = importlib.util.module_from_spec(specification)
        specification.loader.exec_module(module)
        return module.DependencySources

    @staticmethod
    def add_package(cache: Path, name: str, kind: str, pin: str) -> tuple[Path, bool]:
        """Finds the source of a package as CPM does, in the folder of its key or in the shortest start of the hash of its origin whose file holds that hash, and downloads it when the folder is missing."""
        package = cache / name
        package.mkdir(parents=True, exist_ok=True)
        folder = package / pin
        if kind == "origin":
            length = next(length for length in range(4, 41, 4) if not (package / f"{pin[:length]}.hash").exists() or (package / f"{pin[:length]}.hash").read_text(encoding="utf-8") == pin)
            (package / f"{pin[:length]}.hash").write_text(pin, encoding="utf-8")
            folder = package / pin[:length]
        if folder.exists():
            return folder, False

        (folder / "src").mkdir(parents=True)
        (folder / "src" / "version.txt").write_text(pin, encoding="utf-8")
        return folder, True

    @staticmethod
    def job(root: Path, bucket: CiCachesTest.Bucket, pins: str, packages: list[tuple[str, str, str]]) -> tuple[list[str], list[str], Path]:
        """Runs a job on a fresh runner whose CMake tree adds the packages after the restore, and returns the packages it downloaded, the keys it uploaded and the cache of CPM."""
        workspace = root / "workspace"
        cache = workspace / ".cache" / "cpm"
        temporary = root / "temporary"
        tree = workspace / "build" / "engine"
        tree.mkdir(parents=True)
        temporary.mkdir()
        sources = CiCachesTest.sources_class()(bucket, cache, workspace, temporary)
        sources.restore("Linux", pins)

        downloaded = []
        entries = []
        for name, kind, pin in packages:
            folder, fetched = CiCachesTest.add_package(cache, name, kind, pin)
            if fetched:
                downloaded.append(name)
            entries.append(f"CPM_PACKAGE_{name}_SOURCE_DIR:INTERNAL={folder.as_posix()}\n")
        (tree / "CMakeCache.txt").write_text("".join(entries), encoding="utf-8")

        uploaded = len(bucket.uploads)
        sources.save()
        return downloaded, bucket.uploads[uploaded:], cache

    @staticmethod
    def jobs() -> dict[str, str]:
        """The text of each job of the workflow by its name."""
        text = CiCachesTest.WORKFLOW.read_text(encoding="utf-8")
        parts = re.split(r"^  ([a-z0-9-]+):\n", text[text.index("\njobs:\n") :], flags=re.MULTILINE)
        return dict(zip(parts[1::2], parts[2::2], strict=True))

    @staticmethod
    def restores() -> list[re.Match[str]]:
        text = (CiCachesTest.ACTIONS / "build-environment" / "action.yml").read_text(encoding="utf-8")
        return [match for line in text.splitlines() if (match := CiCachesTest.RESTORE.search(line))]

    def test_a_second_run_takes_every_source_from_the_bucket(self, tmp_path: Path, capsys: pytest.CaptureFixture[str]):
        bucket = CiCachesTest.Bucket()
        packages = [("harfbuzz", "origin", CiCachesTest.HARFBUZZ), ("sdl3", "key", CiCachesTest.SDL)]

        first, first_uploads, _ = CiCachesTest.job(tmp_path / "first", bucket, "pins", packages)
        capsys.readouterr()
        second, second_uploads, cache = CiCachesTest.job(tmp_path / "second", bucket, "pins", packages)
        log = capsys.readouterr().out

        assert first == ["harfbuzz", "sdl3"]
        assert [key.split("/")[3] for key in first_uploads] == ["packages", "packages", "lists"]
        assert second == []
        assert second_uploads == []
        assert (cache / "harfbuzz" / "aaef" / "src" / "version.txt").read_text(encoding="utf-8") == CiCachesTest.HARFBUZZ
        assert f'Restored the source "harfbuzz/origin-{CiCachesTest.HARFBUZZ}"' in log
        assert f'Restored the source "sdl3/key-{CiCachesTest.SDL}"' in log
        assert "used 2 sources: 2 came from the bucket and 0 from their origins" in log

    def test_a_new_pin_downloads_and_saves_only_its_source(self, tmp_path: Path):
        bucket = CiCachesTest.Bucket()
        CiCachesTest.job(tmp_path / "main", bucket, "main", [("harfbuzz", "origin", CiCachesTest.HARFBUZZ), ("sdl3", "key", CiCachesTest.SDL)])
        packages = [("harfbuzz", "origin", CiCachesTest.HARFBUZZ_NEXT), ("sdl3", "key", CiCachesTest.SDL)]

        branch, branch_uploads, _ = CiCachesTest.job(tmp_path / "branch", bucket, "branch", packages)
        again, again_uploads, cache = CiCachesTest.job(tmp_path / "again", bucket, "branch", packages)

        assert branch == ["harfbuzz"]
        assert branch_uploads[0] == f"dependencies/sources/Linux/packages/harfbuzz/origin-{CiCachesTest.HARFBUZZ_NEXT}.tar.zst"
        assert branch_uploads[1].startswith("dependencies/sources/Linux/lists/branch/")
        assert len(branch_uploads) == 2
        assert again == []
        assert again_uploads == []
        assert sorted(path.name for path in (cache / "harfbuzz").iterdir()) == ["77b1", "77b1.hash"]

    def test_every_job_that_builds_saves_what_the_bucket_lacks(self):
        builders = ("./.github/actions/build-environment", "./.github/actions/apple-slice")
        slice_actions = re.findall(r"uses: (\S+)", (CiCachesTest.ACTIONS / "apple-slice" / "action.yml").read_text(encoding="utf-8"))
        problems = []
        for name, job in CiCachesTest.jobs().items():
            actions = re.findall(r"uses: (\S+)", job)
            if any(action in builders for action in actions) and actions[-1] not in ("./.github/actions/caches", "./.github/actions/apple-slice"):
                problems.append(name)

        assert problems == []
        assert slice_actions[-1] == "./.github/actions/caches"
        assert 'sources.py" save' in (CiCachesTest.ACTIONS / "caches" / "action.yml").read_text(encoding="utf-8")

    def test_the_sources_and_cpm_are_restored_by_their_own_pins(self):
        environment = (CiCachesTest.ACTIONS / "build-environment" / "action.yml").read_text(encoding="utf-8")
        cpm_restores = [match for match in CiCachesTest.restores() if ".cache/cpm" in match["paths"]]

        assert "sources.py\" restore \"${{ runner.os }}\" \"${{ hashFiles('engine/cmake/cpm.cmake', 'engine/cmake/haylen-dependencies.cmake', 'engine/cmake/patches/**') }}\"" in environment
        assert [(match["key"], match["saving"], match["paths"]) for match in cpm_restores] == [("tools/cpm-${{ hashFiles('engine/cmake/cpm.cmake') }}", "missing", ".cache/cpm/cpm")]

    def test_every_tool_is_cached_by_its_pin(self):
        tools = [match for match in CiCachesTest.restores() if match["key"].startswith("tools/")]
        unpinned = [match["key"] for match in tools if not re.search(r"hashFiles\('|inputs\.sccache-version|outputs\.emscripten", match["key"])]
        # Only a download that the build checks against the SHA-256 of its pin is saved by the runs of every branch.
        every_branch = [match["key"] for match in tools if match["saving"] == "missing" or match["saving"].startswith('"$(downloads')]
        unchecked = [match["key"] for match in tools if (match["key"] in every_branch) == match["key"].startswith("tools/emscripten-")]

        assert len(tools) == 6
        assert unpinned == []
        assert unchecked == []

    def test_a_branch_run_only_adds_the_keys_that_the_bucket_lacks(self, tmp_path: Path):
        bucket = CiCachesTest.Bucket()
        CiCachesTest.job(tmp_path / "main", bucket, "main", [("harfbuzz", "origin", CiCachesTest.HARFBUZZ), ("sdl3", "key", CiCachesTest.SDL)])
        saved = dict(bucket.objects)

        _, uploads, _ = CiCachesTest.job(tmp_path / "branch", bucket, "branch", [("harfbuzz", "origin", CiCachesTest.HARFBUZZ_NEXT), ("sdl3", "key", CiCachesTest.SDL)])

        assert {key: bucket.objects[key] for key in saved} == saved
        assert set(bucket.objects) - set(saved) == set(uploads)

    def test_a_source_that_another_job_saved_first_keeps_that_copy(self, tmp_path: Path, capsys: pytest.CaptureFixture[str]):
        bucket = CiCachesTest.Bucket()
        packages = [("harfbuzz", "origin", CiCachesTest.HARFBUZZ)]
        CiCachesTest.job(tmp_path / "first", bucket, "pins", packages)
        key = f"dependencies/sources/Linux/packages/harfbuzz/origin-{CiCachesTest.HARFBUZZ}.tar.zst"
        stored = bucket.objects[key]
        bucket.hidden = set(bucket.objects)
        capsys.readouterr()

        downloaded, uploads, _ = CiCachesTest.job(tmp_path / "second", bucket, "pins", packages)

        assert downloaded == ["harfbuzz"]
        assert uploads == []
        assert bucket.objects[key] == stored
        assert f'Another job saved the source "harfbuzz/origin-{CiCachesTest.HARFBUZZ}" first' in capsys.readouterr().out

    def test_every_save_only_creates_keys(self):
        caches = (CiCachesTest.ACTIONS / "caches" / "caches.sh").read_text(encoding="utf-8")
        sources = (CiCachesTest.ACTIONS / "caches" / "sources.py").read_text(encoding="utf-8")

        assert '--if-none-match "*"' in caches
        assert "s3://$SCCACHE_BUCKET" not in caches.split("save() {")[1]
        assert '"--if-none-match", "*"' in sources
        assert "def upload" not in sources

    def test_the_files_of_the_pins_check_out_the_same_on_every_system(self):
        cmake = Repository.ROOT / "engine" / "cmake"
        names = [path.relative_to(Repository.ROOT).as_posix() for path in sorted(cmake.rglob("*")) if path.is_file()]
        result = subprocess.run(["git", "check-attr", "eol", "--", *names], cwd=Repository.ROOT, capture_output=True, text=True, check=True)

        assert "engine/cmake/patches/" in result.stdout
        assert [line for line in result.stdout.splitlines() if not line.endswith(": eol: lf")] == []

    def test_a_job_that_used_no_sources_saves_no_list(self, tmp_path: Path):
        bucket = CiCachesTest.Bucket()

        downloaded, uploads, _ = CiCachesTest.job(tmp_path / "job", bucket, "pins", [])

        assert downloaded == []
        assert uploads == []

    def test_an_empty_list_of_the_bucket_restores_nothing(self, tmp_path: Path):
        bucket = CiCachesTest.Bucket()
        bucket.objects["dependencies/sources/Linux/lists/pins/e3b0c44298fc1c14.txt"] = (b"", "2026-11-30T00:00:00+00:00")
        packages = [("harfbuzz", "origin", CiCachesTest.HARFBUZZ)]

        downloaded, uploads, _ = CiCachesTest.job(tmp_path / "job", bucket, "pins", packages)

        assert downloaded == ["harfbuzz"]
        assert len(uploads) == 2

    def test_the_bucket_reads_each_object_in_one_request(self):
        sources = (CiCachesTest.ACTIONS / "caches" / "sources.py").read_text(encoding="utf-8")

        assert '"s3api", "get-object"' in sources
        assert '"s3", "cp"' not in sources
