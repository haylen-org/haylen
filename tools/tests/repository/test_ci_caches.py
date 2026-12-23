import importlib.util
import re
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from types import SimpleNamespace
from typing import ClassVar

import pytest

from haylen.core.repository import Repository


class CiCachesTest:
    """The jobs of CI keep CPM, the source of every dependency and every tool in the bucket under a key of its own pin, so a job downloads from the origin of a dependency only what the bucket lacks."""

    ACTIONS = Repository.ROOT / ".github" / "actions"
    WORKFLOWS = Repository.ROOT / ".github" / "workflows"
    # The actions that set up a build, and the actions that set one up and save the caches at their end, which a job runs as its last action.
    BUILDERS = ("./.github/actions/build-environment", "./.github/actions/apple-slice", "./.github/actions/engine-sdk")
    SAVING = ("apple-slice", "engine-sdk")
    RESTORE = re.compile(r'bash "\$caches" restore "(?P<key>[^"]+)" (?P<saving>\S+) (?P<paths>.+)$')
    HARFBUZZ = "aaef1c0d6e5f4a3b2c1d0e9f8a7b6c5d4e3f2a10"
    HARFBUZZ_NEXT = "77b1e2d3c4b5a6978877665544332211ffeeddcc"
    SDL = "1b01ffc455d944b7"

    class Bucket:
        """A bucket in memory that records the keys that the jobs create and, as the bucket of the compiler cache does, refuses to replace a key it holds. The keys of "hidden" stay out of its listings, as a key that another job stores after a job listed the bucket, and a read of a key of "failing" raises the error of "failure"."""

        def __init__(self) -> None:
            self.objects: dict[str, tuple[bytes, str]] = {}
            self.uploads: list[str] = []
            self.hidden: set[str] = set()
            self.failing: set[str] = set()
            self.failure: type[Exception] = RuntimeError

        def list(self, prefix: str) -> dict[str, SimpleNamespace]:
            return {key: SimpleNamespace(stored=stored, size=len(data)) for key, (data, stored) in self.objects.items() if key.startswith(prefix) and key not in self.hidden}

        def download(self, key: str, size: int, path: Path) -> None:
            if key in self.failing:
                raise self.failure(f'The bucket did not send the object "{key}" of {size} bytes.')
            path.write_bytes(self.objects[key][0])

        def create(self, path: Path, key: str) -> bool:
            if key in self.objects:
                return False
            self.uploads.append(key)
            self.objects[key] = (path.read_bytes(), f"2026-11-30T00:00:{len(self.uploads):02d}+00:00")
            return True

    class AwsCli:
        """Stands for the AWS CLI of the runner: it records each command with its environment and answers it with the exit status and the error output it was given."""

        def __init__(self, status: int = 0, error: str = "") -> None:
            self.status = status
            self.error = error
            self.commands: list[tuple[list[str], dict[str, str]]] = []

        def __call__(self, command: list[str], **options: object) -> subprocess.CompletedProcess[str]:
            self.commands.append((command, options["env"]))
            return subprocess.CompletedProcess(command, self.status, "", self.error)

    class ResettingObject(BaseHTTPRequestHandler):
        """Serves one object through the S3 API as R2 does, with a range or without one, and resets the connection after a third of the first body it sends, as R2 did to a read of CI. It records the range of every read and counts the resets it sent."""

        BODY = bytes(range(256)) * 4096
        # The option of the sockets of macOS that tells how many bytes of the output the reader has not acknowledged.
        SO_NWRITE = 0x1024
        protocol_version = "HTTP/1.1"
        reads: ClassVar[list[str | None]] = []
        resets: ClassVar[int] = 0

        def send_headers(self, status: int, length: int, content_range: str | None) -> None:
            self.send_response(status)
            self.send_header("Content-Length", str(length))
            self.send_header("ETag", '"0123456789abcdef"')
            self.send_header("Last-Modified", "Mon, 30 Nov 2026 00:00:00 GMT")
            self.send_header("Accept-Ranges", "bytes")
            if content_range is not None:
                self.send_header("Content-Range", content_range)
            self.end_headers()

        def do_HEAD(self) -> None:
            self.send_headers(200, len(self.BODY), None)

        def do_GET(self) -> None:
            requested = self.headers.get("Range")
            CiCachesTest.ResettingObject.reads.append(requested)
            first, last = 0, len(self.BODY) - 1
            if requested is None:
                self.send_headers(200, len(self.BODY), None)
            else:
                bounds = re.fullmatch(r"bytes=(\d+)-(\d*)", requested)
                assert bounds is not None
                first = int(bounds[1])
                last = min(int(bounds[2] or last), last)
                self.send_headers(206, last - first + 1, f"bytes {first}-{last}/{len(self.BODY)}")
            body = self.BODY[first : last + 1]
            if len(CiCachesTest.ResettingObject.reads) > 1:
                self.wfile.write(body)
                return

            # The reset follows the bytes that the reader acknowledged, since a reset that overtakes them misses the sequence that the reader expects and is dropped, and a reader that acknowledges nothing for 10 seconds gets no reset, which the test counts.
            self.wfile.write(body[: len(body) // 3])
            deadline = time.monotonic() + 10
            while CiCachesTest.ResettingObject.unacknowledged(self.connection) > 0:
                if time.monotonic() > deadline:
                    return
                time.sleep(0.001)

            # A linger of no time makes the close send a reset instead of the end of the stream.
            self.connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            self.rfile.close()
            self.connection.close()
            self.close_connection = True
            CiCachesTest.ResettingObject.resets += 1

        @staticmethod
        def unacknowledged(connection: socket.socket) -> int:
            """The bytes that the connection sent and its reader has not acknowledged yet, which macOS reports as an option of the socket and Linux through the size of the output queue."""
            if sys.platform == "darwin":
                return connection.getsockopt(socket.SOL_SOCKET, CiCachesTest.ResettingObject.SO_NWRITE)
            # The modules of the terminal of POSIX systems exist only there, and the test skips on Windows before it reaches them.
            fcntl = importlib.import_module("fcntl")
            termios = importlib.import_module("termios")
            queue = fcntl.ioctl(connection.fileno(), termios.TIOCOUTQ, bytes(4))
            return struct.unpack("i", queue)[0]

        def log_message(self, format: str, *arguments: object) -> None:
            pass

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
        """The text of each job of every workflow by its workflow and its name."""
        jobs: dict[str, str] = {}
        for path in sorted(CiCachesTest.WORKFLOWS.glob("*.yml")):
            text = path.read_text(encoding="utf-8")
            parts = re.split(r"^  ([a-z0-9-]+):\n", text[text.index("\njobs:\n") :], flags=re.MULTILINE)
            jobs.update({f"{path.name}, {name}": job for name, job in zip(parts[1::2], parts[2::2], strict=True)})
        return jobs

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
        endings = ("./.github/actions/caches", *(f"./.github/actions/{action}" for action in CiCachesTest.SAVING))
        problems = []
        for name, job in CiCachesTest.jobs().items():
            actions = re.findall(r"uses: (\S+)", job)
            if any(action in CiCachesTest.BUILDERS for action in actions) and actions[-1] not in endings:
                problems.append(name)

        assert problems == []
        for action in CiCachesTest.SAVING:
            steps = re.findall(r"uses: (\S+)", (CiCachesTest.ACTIONS / action / "action.yml").read_text(encoding="utf-8"))
            assert steps[-1] == "./.github/actions/caches", f"The action {action} ends without saving the caches."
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

    def test_nothing_uses_the_cache_of_github(self):
        problems = []
        for path in sorted([*CiCachesTest.WORKFLOWS.glob("*.yml"), *CiCachesTest.ACTIONS.glob("*/action.yml")]):
            text = path.read_text(encoding="utf-8")
            steps = re.split(r"\n(?= *- )", text)
            if re.search(r"uses: actions/cache[@/]", text) or any("setup-uv@" in step and "enable-cache: false" not in step for step in steps):
                problems.append(path.relative_to(Repository.ROOT).as_posix())

        assert problems == []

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
        bucket.failing = {"dependencies/sources/Linux/lists/pins/e3b0c44298fc1c14.txt"}
        packages = [("harfbuzz", "origin", CiCachesTest.HARFBUZZ)]

        downloaded, uploads, _ = CiCachesTest.job(tmp_path / "job", bucket, "pins", packages)

        assert downloaded == ["harfbuzz"]
        assert len(uploads) == 2

    def test_the_bucket_reads_through_the_client_that_reads_a_reset_part_again(self, monkeypatch: pytest.MonkeyPatch, tmp_path: Path):
        aws = CiCachesTest.AwsCli()
        monkeypatch.setattr(subprocess, "run", aws)
        bucket = CiCachesTest.sources_class().Bucket("haylen-ci", "https://bucket.example", "auto")
        bucket.download("dependencies/sources/Linux/packages/volk/origin-0427.tar.zst", 76873, tmp_path / "source.tar.zst")
        command, environment = aws.commands[0]
        configuration = Path(environment["AWS_CONFIG_FILE"])
        caches = (CiCachesTest.ACTIONS / "caches" / "caches.sh").read_text(encoding="utf-8")

        assert command[:3] == ["aws", "s3", "cp"]
        assert configuration == CiCachesTest.ACTIONS / "caches" / "aws-cli.config"
        assert "preferred_transfer_client = crt" in configuration.read_text(encoding="utf-8")
        assert "max_concurrent_requests = 10" in configuration.read_text(encoding="utf-8")
        assert 'AWS_CONFIG_FILE="$(dirname "${BASH_SOURCE[0]}")/aws-cli.config"' in caches
        assert "s3api get-object" not in caches

    def test_a_read_whose_connection_the_bucket_resets_reads_the_part_again(self, monkeypatch: pytest.MonkeyPatch, tmp_path: Path):
        if sys.platform == "win32":
            pytest.skip("Python on Windows cannot tell when the reader of a connection acknowledged its bytes, which the reset of the test waits for.")
        if shutil.which("aws") is None:
            pytest.skip('This machine lacks the AWS CLI, whose command "aws s3 cp" reads the caches of CI.')
        for name in ("AWS_PROFILE", "AWS_ENDPOINT_URL", "AWS_ENDPOINT_URL_S3", "AWS_SESSION_TOKEN"):
            monkeypatch.delenv(name, raising=False)
        monkeypatch.setenv("AWS_ACCESS_KEY_ID", "key")
        monkeypatch.setenv("AWS_SECRET_ACCESS_KEY", "secret")
        monkeypatch.setenv("AWS_SHARED_CREDENTIALS_FILE", str(tmp_path / "credentials"))
        CiCachesTest.ResettingObject.reads = []
        CiCachesTest.ResettingObject.resets = 0
        server = ThreadingHTTPServer(("127.0.0.1", 0), CiCachesTest.ResettingObject)
        serving = threading.Thread(target=server.serve_forever)
        serving.start()
        bucket = CiCachesTest.sources_class().Bucket("haylen-ci", f"http://127.0.0.1:{server.server_address[1]}", "auto")
        archive = tmp_path / "source.tar.zst"

        try:
            bucket.download("dependencies/sources/Linux/packages/volk/origin-0427.tar.zst", len(CiCachesTest.ResettingObject.BODY), archive)
        finally:
            server.shutdown()
            serving.join()
            server.server_close()

        assert archive.read_bytes() == CiCachesTest.ResettingObject.BODY
        assert CiCachesTest.ResettingObject.resets == 1
        assert len(CiCachesTest.ResettingObject.reads) == 2
        assert CiCachesTest.ResettingObject.reads[0] == CiCachesTest.ResettingObject.reads[1]

    def test_a_read_that_fails_names_the_object_its_size_and_the_time(self, monkeypatch: pytest.MonkeyPatch, tmp_path: Path):
        stalled = 'aws: [ERROR]: Read timeout on endpoint URL: "None"'
        monkeypatch.setattr(subprocess, "run", CiCachesTest.AwsCli(1, stalled))
        sources = CiCachesTest.sources_class()
        bucket = sources.Bucket("haylen-ci", "https://bucket.example", "auto")

        with pytest.raises(sources.BucketError) as failure:
            bucket.download("dependencies/sources/Linux/packages/llhttp/origin-34bd.tar.zst", 77412, tmp_path / "source.tar.zst")

        assert re.fullmatch(
            r'The bucket "haylen-ci" did not complete the command "aws s3 cp" for the object "dependencies/sources/Linux/packages/llhttp/origin-34bd\.tar\.zst" of 77412 bytes after \d+ seconds: aws: \[ERROR\]: Read timeout on endpoint URL: "None"',
            str(failure.value),
        )

    def test_a_write_of_a_key_that_another_job_stored_first_is_no_failure(self, monkeypatch: pytest.MonkeyPatch, tmp_path: Path):
        refused = "An error occurred (PreconditionFailed) when calling the PutObject operation: At least one of the pre-conditions you specified did not hold"
        monkeypatch.setattr(subprocess, "run", CiCachesTest.AwsCli(254, refused))
        archive = tmp_path / "source.tar.zst"
        archive.write_bytes(b"source")

        created = CiCachesTest.sources_class().Bucket("haylen-ci", "https://bucket.example", "auto").create(archive, "dependencies/sources/Linux/packages/volk/origin-0427.tar.zst")

        assert created is False

    def test_a_restore_names_every_source_that_did_not_arrive(self, tmp_path: Path, capsys: pytest.CaptureFixture[str]):
        bucket = CiCachesTest.Bucket()
        packages = [("harfbuzz", "origin", CiCachesTest.HARFBUZZ), ("sdl3", "key", CiCachesTest.SDL), ("lua", "key", "5dba9aaabd2c7745")]
        CiCachesTest.job(tmp_path / "first", bucket, "pins", packages)
        sources = CiCachesTest.sources_class()
        bucket.failure = sources.BucketError
        bucket.failing = {f"dependencies/sources/Linux/packages/harfbuzz/origin-{CiCachesTest.HARFBUZZ}.tar.zst", f"dependencies/sources/Linux/packages/sdl3/key-{CiCachesTest.SDL}.tar.zst"}
        (tmp_path / "second").mkdir()
        capsys.readouterr()

        with pytest.raises(SystemExit) as stop:
            sources(bucket, tmp_path / "second" / "cpm", tmp_path / "second", tmp_path / "second").restore("Linux", "pins")
        log = capsys.readouterr().out

        assert str(stop.value) == "::error::2 of the 3 sources did not restore from the bucket."
        assert sorted(line for line in log.splitlines() if line.startswith("::error::")) == sorted(
            f'::error::The bucket did not send the object "{key}" of {len(bucket.objects[key][0])} bytes.' for key in bucket.failing
        )
        assert 'Restored the source "lua/key-5dba9aaabd2c7745" of ' in log
