import hashlib
import io
import json
import os
import shutil
import sys
import tarfile
import tempfile
import time
from collections.abc import Iterator, Mapping
from compression import zstd
from pathlib import Path
from types import MappingProxyType

from bucket import Bucket


class ShaderStages:
    """Restores and saves the stages that the shader compiler keeps in the folder "haylen-shader-stages" of the cache of CPM, one archive in the bucket of the compiler cache for each set of stages.

    The command "restore <kind> <compiler> <sources>" restores the archive of the hash of the shader sources, or else the newest one of the kind, which names the system or the slice of the job and its configuration, since a stage of another one never serves it. It takes only archives of the hash of the pin of the compiler, since no compiler takes a stage of another one, which would only fill the folder. The command "save <outcome>" uploads an archive once the job made a stage, and otherwise nothing. A save only creates keys and never replaces an object, and the compiler finds a stage by the code that it compiles from, so no archive gives a build a stage of other code.

    The compiler dates a stage each time it takes or makes it, and the restore dates the stages it brings long before the job, so the dates tell the stages that the builds of the job used. A step that compiled the shaders and succeeded used every stage of them, and the archive of its job, whose name starts with "whole-", holds those alone, so the stages of code that no longer exists leave the bucket. A step that failed or ran out of time used only some of them, and the archive, whose name starts with "part-", also holds the restored ones that it did not come to, which the next job may need. A restore takes a whole archive before any part of the same sources.

    The compiler keeps each stage as a frame of Zstandard of its own, and the stages of one shader share most of their bytes, so the archive holds them unpacked and compresses them together, and the restore packs each one again. The variants of a shader have about the same size, so the archive orders the stages of each stretch of time by their size, which puts those that share the most next to each other and takes about a third off the archive of a cold job.

    The compiler removes the stages with the oldest date once its folder passes a limit, which the restore hands the builds of the job, and tells nobody. The stages that the job did not use leave first. The script keeps a mark in the folder that is older than every stage, so once the mark is gone and no unused stage is left, a stage that the job used may be gone too, and the save uploads nothing.
    """

    PREFIX = "shaders"
    STATE = "haylen-shader-stages.json"
    FOLDER = "haylen-shader-stages"
    MARK = "haylen-untrimmed"
    WHOLE = "whole-"
    PART = "part-"
    # The outcome of a step that succeeded, as GitHub names it.
    SUCCEEDED = "success"
    # The largest size in GiB at which the compiler trims the folder in a job, which holds every stage of the engine and its tests with a change of the largest shader, by kind where a kind needs more: the packages of Windows carry two more languages than those of the other systems. A disk with less than twice as much free as the job starts, such as that of a runner of macOS, gives the folder half of what it has.
    SIZE = 13
    SIZES = MappingProxyType({"windows-debug": 20})
    SIZE_VARIABLE = "HAYLEN_SHADER_STAGES_SIZE"
    # The largest archive in bytes that a save uploads.
    BOUND = 4_000_000_000
    # The share of the bound from which a save warns on the page of the run, before an archive passes the bound and every run compiles again what the bucket no longer takes.
    WARNED = 0.8
    # The stages of one shader lie further apart than the window of the level, so the archive finds what they share through the long distances of Zstandard, within the largest window that every reader takes.
    COMPRESSION = MappingProxyType(
        {
            zstd.CompressionParameter.compression_level: 3,
            zstd.CompressionParameter.enable_long_distance_matching: 1,
            zstd.CompressionParameter.window_log: 27,
            zstd.CompressionParameter.nb_workers: os.cpu_count() or 1,
        }
    )
    # The bytes unpacked of the stages that the archive orders by their size together.
    STRETCH = 1_500_000_000
    # The most bytes that the header of a frame of Zstandard takes, which tells the size of the stage unpacked.
    HEADER = 18
    # The compiler packs a stage at the same level with a checksum, which tells it a file that is not whole.
    PACKING = MappingProxyType({zstd.CompressionParameter.compression_level: 1, zstd.CompressionParameter.checksum_flag: 1})

    def __init__(self, bucket: Bucket, folder: Path, temporary: Path) -> None:
        self.bucket = bucket
        self.folder = folder
        self.temporary = temporary
        self.state = temporary / ShaderStages.STATE
        self.mark = folder / ShaderStages.MARK

    @staticmethod
    def main() -> None:
        stages = ShaderStages(Bucket.of_job(), Path(os.environ["CPM_SOURCE_CACHE"]) / ShaderStages.FOLDER, Path(os.environ["RUNNER_TEMP"]))
        command = sys.argv[1:]
        # Each line reaches the log of the job as it is printed, so its time tells when its step ended.
        sys.stdout.reconfigure(line_buffering=True)
        try:
            if len(command) == 4 and command[0] == "restore":
                # The disk tells its free size only through a folder that exists.
                stages.folder.mkdir(parents=True, exist_ok=True)
                size = stages.limit(command[1])
                stages.restore(f"{command[1]}/{command[2]}", command[3], size)
                with Path(os.environ["GITHUB_ENV"]).open("a", encoding="utf-8") as variables:
                    variables.write(f"{ShaderStages.SIZE_VARIABLE}={size}\n")
            elif len(command) == 2 and command[0] == "save":
                stages.save(command[1] == ShaderStages.SUCCEEDED)
            else:
                sys.exit('Run the script with "restore <kind> <compiler> <sources>" or with "save <outcome>".')
        except Bucket.Error as failure:
            sys.exit(f"::error::{failure}")

    def limit(self, kind: str) -> int:
        """The size in GiB that the folder of the stages of a kind takes at most in this job."""
        return min(ShaderStages.SIZES.get(kind, ShaderStages.SIZE), self.free() // (2 * 1024**3))

    def restore(self, kind: str, sources: str, size: int) -> None:
        print(f"The disk of the stages has {self.free()} bytes free as the job starts, and the folder of the stages takes at most {size} GiB of it.")
        objects = self.bucket.list(f"{ShaderStages.PREFIX}/{kind}/")
        exact = [key for key in objects if key.startswith(f"{ShaderStages.PREFIX}/{kind}/{sources}/")]
        # The parts of the same sources grow from one job that stopped to the next one, so the largest holds the most.
        whole = [key for key in exact if key.rpartition("/")[2].startswith(ShaderStages.WHOLE)]
        key = max(whole or exact, key=lambda key: objects[key].size) if exact else max(objects, key=lambda key: objects[key].stored, default=None)
        if key is None:
            print(f'The bucket holds no stages of "{kind}" yet, so the job compiles every stage.')
        else:
            self.fetch(key, objects[key].size)
        self.record(kind, sources, time.time_ns())

    def fetch(self, key: str, size: int) -> None:
        start = time.monotonic()
        free = self.free()
        count = unpacked = 0
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            archive = Path(temporary) / "stages.tar.zst"
            self.bucket.download(key, size, archive)
            fetched = time.monotonic() - start
            with tarfile.open(archive, "r|zst") as contents:
                for member in contents:
                    # The filter refuses a member that leaves the folder.
                    path = self.folder / tarfile.data_filter(member, str(self.folder)).name
                    content = contents.extractfile(member).read()
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(zstd.compress(content, options=dict(ShaderStages.PACKING)))
                    count += 1
                    # The place in the archive stands for the time of the use, older than that of any stage that the build takes, so the next archive keeps the order.
                    os.utime(path, (count, count))
                    unpacked += len(content)
            print(f"The disk of the stages had {free} bytes free before the fetch and has {self.free()} bytes free with the archive and the stages.")
        print(f'Restored {count} stages from "{key}", {unpacked} bytes unpacked and {size} bytes compressed, in {time.monotonic() - start:.0f} seconds, {fetched:.0f} of them to fetch the archive.')

    def record(self, kind: str, sources: str, started: int) -> None:
        """Records the stages that the folder holds, so the next save tells whether the job made one since, with the time from which the builds of the job use stages, and leaves the mark that a trim removes."""
        self.state.write_text(json.dumps({"kind": kind, "sources": sources, "stages": self.stages(), "started": started}), encoding="utf-8")
        self.mark.touch()
        os.utime(self.mark, (0, 0))

    def save(self, succeeded: bool) -> None:
        if not self.state.is_file():
            print("The job keeps no stages of shaders.")
            return
        state = json.loads(self.state.read_text(encoding="utf-8"))
        held = self.stages()
        # The compiler writes a stage again over one that is damaged, whose size then differs.
        made = [name for name, size in held.items() if state["stages"].get(name) != size]
        if not made:
            print(f"The job made none of the {len(held)} stages since it restored or saved them, so it uploads nothing.")
            return

        used = {name: size for name, size in held.items() if (self.folder / name).stat().st_mtime_ns >= state["started"]}
        if not self.mark.is_file() and len(used) == len(held):
            print(
                f'::warning::The compiler trimmed the folder of the stages of "{state["kind"]}" during the job down to stages that the job used, since they alone pass the limit of {os.environ[ShaderStages.SIZE_VARIABLE]} GiB, which the "SIZE", the "SIZES" and the free disk give in `.github/actions/caches/stages.py`, and left {len(held)} stages in {sum(held.values())} bytes. '
                "The folder may lack stages that the build took, so the job uploads nothing."
            )
            return

        print(
            f'The folder of the stages of "{state["kind"]}" holds {len(held)} stages in {sum(held.values())} bytes. The job used {len(used)} of them in {sum(used.values())} bytes and made {len(made)}.'
        )
        prefix = f"{ShaderStages.PREFIX}/{state['kind']}/{state['sources']}"
        if succeeded:
            self.store(f"{prefix}/{ShaderStages.WHOLE}", used)
        else:
            self.store(f"{prefix}/{ShaderStages.PART}", held)
        self.record(state["kind"], state["sources"], state["started"])

    def store(self, start: str, held: Mapping[str, int]) -> None:
        begun = time.monotonic()
        free = self.free()
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            archive = Path(temporary) / "stages.tar.zst"
            sizes = self.write(archive, held)
            size = archive.stat().st_size
            print(f"The disk of the stages had {free} bytes free before the save and has {self.free()} bytes free with the archive.")
            measure = f"{len(sizes)} stages, {sum(sizes.values())} bytes unpacked and {size} bytes compressed"
            if size > ShaderStages.BOUND:
                print(
                    f"::warning::The archive of {measure} took {time.monotonic() - begun:.0f} seconds and is larger than the bound of {ShaderStages.BOUND} bytes, "
                    'the "BOUND" of `.github/actions/caches/stages.py`, so the job uploads nothing.'
                )
                return
            if size > ShaderStages.WARNED * ShaderStages.BOUND:
                print(
                    f'::warning::The archive of the stages of "{start.split("/")[1]}" takes {size} bytes, more than {ShaderStages.WARNED:.0%} of the bound of {ShaderStages.BOUND} bytes, '
                    'the "BOUND" of `.github/actions/caches/stages.py`. Beyond the bound the jobs upload no stages, and every run compiles the changed ones again.'
                )

            key = ShaderStages.key(start, sizes)
            created = self.bucket.create(archive, key)
        if not created:
            print(f'Another job saved the stages "{key}" first, so the bucket keeps that copy.')
            return
        print(f'Saved {measure}, as "{key}" in {time.monotonic() - begun:.0f} seconds.')

    def write(self, archive: Path, held: Mapping[str, int]) -> dict[str, int]:
        """Writes the stages unpacked into the archive, straight from memory, and maps each one to its size there."""
        sizes = {}
        damaged = 0
        with tarfile.open(archive, "w:zst", options=dict(ShaderStages.COMPRESSION)) as contents:
            for name in self.ordered(held):
                try:
                    content = zstd.decompress((self.folder / name).read_bytes())
                except zstd.ZstdError:
                    damaged += 1
                    continue
                member = tarfile.TarInfo(name)
                member.size = len(content)
                contents.addfile(member, io.BytesIO(content))
                sizes[name] = len(content)
        if damaged:
            print(f"The archive leaves out {damaged} stages that are not whole, as a build that stopped while it wrote them leaves them, so the next build compiles them.")
        return sizes

    def ordered(self, held: Mapping[str, int]) -> Iterator[str]:
        """The names of the stages in the order of the archive, which orders each stretch of the time of their use by their size unpacked."""
        stretch: dict[str, int] = {}
        bytes_held = 0
        for name in held:
            stretch[name] = self.unpacked(name)
            bytes_held += stretch[name]
            if bytes_held >= ShaderStages.STRETCH:
                yield from sorted(stretch, key=stretch.__getitem__)
                stretch = {}
                bytes_held = 0
        yield from sorted(stretch, key=stretch.__getitem__)

    def unpacked(self, name: str) -> int:
        """The size of a stage unpacked, which the header of its frame tells, or nothing for a file that holds no frame, which the archive then leaves out."""
        with (self.folder / name).open("rb") as stage:
            header = stage.read(ShaderStages.HEADER)
        try:
            return zstd.get_frame_info(header).decompressed_size or 0
        except zstd.ZstdError:
            return 0

    def stages(self) -> dict[str, int]:
        """Maps the name of every stage of the folder, its path there, to its size, in the order of the time of their use, which puts the stages of one shader next to each other."""
        files = [(path, path.stat()) for path in self.folder.rglob("*") if path.is_file() and path != self.mark]
        files.sort(key=lambda file: (file[1].st_mtime_ns, file[0]))
        return {path.relative_to(self.folder).as_posix(): status.st_size for path, status in files}

    def free(self) -> int:
        return shutil.disk_usage(self.folder).free

    @staticmethod
    def key(start: str, sizes: Mapping[str, int]) -> str:
        """The key of an archive, its start with the hash of the names and the sizes of its stages, so two jobs that hold the same stages write the same key."""
        digest = hashlib.sha256("".join(f"{name} {size}\n" for name, size in sorted(sizes.items())).encode()).hexdigest()[:16]
        return f"{start}{digest}.tar.zst"


if __name__ == "__main__":
    ShaderStages.main()
