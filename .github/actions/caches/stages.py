import hashlib
import io
import json
import os
import shutil
import sys
import tarfile
import tempfile
import time
import zlib
from collections.abc import Collection, Iterable, Iterator, Mapping
from compression import zstd
from pathlib import Path
from types import MappingProxyType

from bucket import Bucket


class ShaderStages:
    """Restores and saves the stages that the shader compiler keeps in the folder "haylen-shader-stages" of the cache of CPM, one set of archives in the bucket of the compiler cache for each set of stages.

    The command "restore <kind> <extent>" restores the set of the hash of the shader sources, or else the newest one of the kind, which names the system or the slice of the job and its configuration, since a stage of another one never serves it. It takes only sets of the hash of the pin of the compiler, since no compiler takes a stage of another one, which would only fill the folder. The command "save <outcome>" uploads a set once the job made a stage, and otherwise nothing. A save only creates keys and never replaces an object, and the compiler finds a stage by the code that it compiles from, so no archive gives a build a stage of other code.

    The bucket takes an object of 5 GiB at most in one request, while the stages of Windows, whose packages carry the most languages, take more than that compressed. So a set is one archive or several, whose names tell their number and the count of all, and the name of a stage alone decides which of them holds it, so jobs that hold the same stages write the same archives. Each archive holds whole stages and serves without the others.

    The compiler dates a stage each time it takes or makes it, and the restore dates the stages it brings long before the job, so the dates tell the stages that the builds of the job used. A step that compiled the shaders and succeeded used every stage of them, and the set of its job, whose name starts with "whole-", holds those alone, so the stages of code that no longer exists leave the bucket. A step that failed or ran out of time used only some of them, and the set, whose name starts with "part-", also holds the restored ones that it did not come to, which the next job may need. A set counts as whole only when its keys prove that all of its archives are there, and every other set of the same sources serves as a part. A restore takes a whole set before any part.

    The compiler keeps each stage as a frame of Zstandard of its own, and the stages of one shader share most of their bytes, so an archive holds them unpacked and compresses them together, and the restore packs each one again. The variants of a shader have about the same size, so an archive orders the stages of each stretch of time by their size, which puts those that share the most next to each other and takes about a third off the archive of a cold job.

    The compiler also keeps each finished shader package, which spares every stage behind it, so a job whose shaders did not change takes the packages alone, a few hundred megabytes instead of tens of gigabytes. Their archives, whose names start with "packages-" and on macOS the version of the image of the runner, whose Xcode compiles the Metal libraries, hold the packages that a job used for the sources of the key. The command "finished <kind>" tells the job, in its output "finished", whether the bucket holds them for its sources. The extent "packages" of a restore takes them where the bucket holds them, and the extent "stages" never does, for a job whose packages no other job makes. A job that takes the packages alone and makes a stage all the same leaves a mark whose name starts with "stages-needed-", so the next jobs of these sources and this image take the stages.

    The compiler removes the stages with the oldest date once its folder passes a limit, which the restore hands the builds of the job, and tells nobody. The stages that the job did not use leave first. The script keeps a mark in the folder that is older than every stage, so once the mark is gone and no unused stage is left, a stage that the job used may be gone too, and the save uploads nothing.
    """

    PREFIX = "shaders"
    STATE = "haylen-shader-stages.json"
    FOLDER = "haylen-shader-stages"
    MARK = "haylen-untrimmed"
    WHOLE = "whole-"
    PART = "part-"
    PACKAGES = "packages-"
    NEEDED = "stages-needed-"
    # The extent of a restore that takes finished packages alone where the bucket holds them.
    PACKAGES_ALONE = "packages"
    # The variable of a hosted runner that names the version of its image, and the image of every system whose packages come from the shader compiler alone.
    IMAGE_VARIABLE = "ImageVersion"
    ANY_IMAGE = "any"
    # The pin of the shader compiler, and the files that decide the packages of a kind besides it.
    PIN = "engine/cmake/haylen-shader-compiler.json"
    SOURCES = ("engine/shaders/**/*", "engine/tests/**/*.glsl", "engine/tests/**/*.materialgraph", "engine/cmake/haylen-gpu.cmake", "engine/cmake/haylen-shaders.cmake")
    # An entry of the compiler starts with the digest of the compiler, after its length in two bytes, and then the step that made it, whose number for a finished package is the one of `StageCache::Step::Package` in the source of the compiler.
    PACKAGE_STEP = 6
    LENGTH_BYTES = 2
    # The bytes of a packed entry that hold its first block, which Zstandard only unpacks whole, and the bytes unpacked that hold the digest and the step.
    FIRST_BLOCK = 132_000
    ENTRY_START = 256
    # The outcome of a step that succeeded, as GitHub names it.
    SUCCEEDED = "success"
    # The variable that hands the builds of the job the size in GiB at which the compiler trims the folder.
    SIZE_VARIABLE = "HAYLEN_SHADER_STAGES_SIZE"
    # The end of the name of every archive, after its number.
    SUFFIX = ".tar.zst"
    # The largest archive in bytes that a save uploads, below the 5 GiB that the bucket takes in one request.
    BOUND = 5_000_000_000
    # The bytes unpacked that one archive of a set holds on average, which compress into about a third of the bound.
    VOLUME = 20_000_000_000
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
        # The name of a set ends at its first dot, so the version takes dashes.
        self.image = os.environ.get(ShaderStages.IMAGE_VARIABLE, "own").replace(".", "-") if sys.platform == "darwin" else ShaderStages.ANY_IMAGE

    @staticmethod
    def main() -> None:
        stages = ShaderStages(Bucket.of_job(), Path(os.environ["CPM_SOURCE_CACHE"]) / ShaderStages.FOLDER, Path(os.environ["RUNNER_TEMP"]))
        command = sys.argv[1:]
        # Each line reaches the log of the job as it is printed, so its time tells when its step ended.
        sys.stdout.reconfigure(line_buffering=True)
        try:
            if len(command) == 3 and command[0] == "restore":
                # The disk tells its free size only through a folder that exists.
                stages.folder.mkdir(parents=True, exist_ok=True)
                size = stages.limit()
                stages.restore(f"{command[1]}/{ShaderStages.digest(ShaderStages.PIN)}", ShaderStages.digest(*ShaderStages.SOURCES), size, command[2] == ShaderStages.PACKAGES_ALONE)
                with Path(os.environ["GITHUB_ENV"]).open("a", encoding="utf-8") as variables:
                    variables.write(f"{ShaderStages.SIZE_VARIABLE}={size}\n")
            elif len(command) == 2 and command[0] == "finished":
                finished = stages.finished(f"{command[1]}/{ShaderStages.digest(ShaderStages.PIN)}", ShaderStages.digest(*ShaderStages.SOURCES))
                print(f'The bucket {"holds" if finished else "lacks"} the finished shader packages of "{command[1]}" for the sources of this commit.')
                with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as outputs:
                    outputs.write(f"finished={'true' if finished else 'false'}\n")
            elif len(command) == 2 and command[0] == "save":
                stages.save(command[1] == ShaderStages.SUCCEEDED)
            else:
                sys.exit('Run the script with "restore <kind> <extent>", "finished <kind>" or "save <outcome>".')
        except Bucket.Error as failure:
            sys.exit(f"::error::{failure}")

    @staticmethod
    def digest(*patterns: str) -> str:
        """The hash of the files of the checkout that the patterns name, with their paths, the same on every system."""
        files = sorted({path.as_posix() for pattern in patterns for path in Path().glob(pattern) if path.is_file()})
        digest = hashlib.sha256()
        for file in files:
            digest.update(f"{file}\0{hashlib.sha256(Path(file).read_bytes()).hexdigest()}\n".encode())
        return digest.hexdigest()

    @staticmethod
    def sets_of(objects: Mapping[str, Bucket.Object]) -> dict[str, dict[str, Bucket.Object]]:
        """The archives of each set among the objects, by the name of the set."""
        sets: dict[str, dict[str, Bucket.Object]] = {}
        for key, item in objects.items():
            if ShaderStages.is_archive(key):
                sets.setdefault(ShaderStages.set_of(key), {})[key] = item
        return sets

    def finished_sets(self, start: str, objects: Mapping[str, Bucket.Object]) -> list[str]:
        """The names of the complete sets of finished packages of the image of the runner, below the start of the keys of its kind and its sources."""
        return [name for name, keys in ShaderStages.sets_of(objects).items() if name.startswith(f"{start}/{ShaderStages.PACKAGES}{self.image}-") and ShaderStages.is_complete(name, keys)]

    def finished(self, kind: str, sources: str) -> bool:
        """Whether a job of these sources would take finished packages alone."""
        start = f"{ShaderStages.PREFIX}/{kind}/{sources}"
        objects = self.bucket.list(f"{start}/")
        return bool(self.finished_sets(start, objects)) and f"{start}/{ShaderStages.NEEDED}{self.image}" not in objects

    def limit(self) -> int:
        """The size in GiB that the folder of the stages takes at most in this job, half of what the disk has free, since a job that changed every stage holds the restored ones and its own until it saves."""
        return self.free() // (2 * 1024**3)

    def restore(self, kind: str, sources: str, size: int, packages_alone: bool) -> None:
        print(f"The disk of the stages has {self.free()} bytes free as the job starts, and the folder of the stages takes at most {size} GiB of it.")
        objects = self.bucket.list(f"{ShaderStages.PREFIX}/{kind}/")
        sets = ShaderStages.sets_of(objects)
        start = f"{ShaderStages.PREFIX}/{kind}/{sources}"
        finished = self.finished_sets(start, objects)
        needed = f"{start}/{ShaderStages.NEEDED}{self.image}" in objects
        if packages_alone and finished and not needed:
            restored = 0
            for key, item in sorted(sets[finished[0]].items()):
                restored = self.fetch(key, item.size, restored)
            self.record(kind, sources, time.time_ns(), packages_alone=True, packages_kept=True)
            return
        sets = {name: keys for name, keys in sets.items() if not name.rpartition("/")[2].startswith(ShaderStages.PACKAGES)}
        exact = [name for name in sets if name.startswith(f"{ShaderStages.PREFIX}/{kind}/{sources}/")]
        # A set counts as whole only when its keys prove it, and every other set of the same sources serves as a part.
        whole = [name for name in exact if ShaderStages.is_whole(name, sets[name])]
        if exact:
            # The parts of the same sources grow from one job that stopped to the next one, so the largest holds the most.
            chosen = max(whole or exact, key=lambda name: sum(item.size for item in sets[name].values()))
        else:
            chosen = max(sets, key=lambda name: max(item.stored for item in sets[name].values()), default=None)

        if chosen is None:
            print(f'The bucket holds no stages of "{kind}" yet, so the job compiles every stage.')
        else:
            restored = 0
            for key, item in sorted(sets[chosen].items()):
                restored = self.fetch(key, item.size, restored)
        self.record(kind, sources, time.time_ns(), packages_alone=False, packages_kept=bool(finished))

    def fetch(self, key: str, size: int, restored: int) -> int:
        """Restores the stages of an archive after the ones that the archives before it brought, and returns how many the folder took from all of them."""
        start = time.monotonic()
        free = self.free()
        count, unpacked = restored, 0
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
        print(
            f'Restored {count - restored} stages from "{key}", {unpacked} bytes unpacked and {size} bytes compressed, in {time.monotonic() - start:.0f} seconds, {fetched:.0f} of them to fetch the archive.'
        )
        return count

    def record(self, kind: str, sources: str, started: int, *, packages_alone: bool, packages_kept: bool) -> None:
        """Records the stages that the folder holds, so the next save tells whether the job made one since, with the time from which the builds of the job use stages, whether the job took finished packages alone and whether the bucket holds those of its sources, and leaves the mark that a trim removes."""
        state = {"kind": kind, "sources": sources, "stages": self.stages(), "started": started, "packagesAlone": packages_alone, "packagesKept": packages_kept}
        self.state.write_text(json.dumps(state), encoding="utf-8")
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
        prefix = f"{ShaderStages.PREFIX}/{state['kind']}/{state['sources']}"
        if state["packagesAlone"]:
            if made:
                self.mark_needed(f"{prefix}/{ShaderStages.NEEDED}{self.image}", len(made))
            else:
                print(f"The job found each of its shader packages among the {len(held)} finished ones that it restored, so it uploads nothing.")
            return
        if not made and (state["packagesKept"] or not succeeded):
            print(f"The job made none of the {len(held)} stages since it restored or saved them, so it uploads nothing.")
            return

        used = {name: size for name, size in held.items() if (self.folder / name).stat().st_mtime_ns >= state["started"]}
        if not self.mark.is_file() and len(used) == len(held):
            print(
                f'::warning::The compiler trimmed the folder of the stages of "{state["kind"]}" during the job down to stages that the job used, since they alone pass the limit of {os.environ[ShaderStages.SIZE_VARIABLE]} GiB, half of the disk that was free as it started, and left {len(held)} stages in {sum(held.values())} bytes. '
                "The folder may lack stages that the build took, so the job uploads nothing."
            )
            return

        print(
            f'The folder of the stages of "{state["kind"]}" holds {len(held)} stages in {sum(held.values())} bytes. The job used {len(used)} of them in {sum(used.values())} bytes and made {len(made)}.'
        )
        if succeeded and not state["packagesKept"]:
            packages = [name for name in used if self.is_package(name)]
            if packages:
                self.store(f"{prefix}/{ShaderStages.PACKAGES}{self.image}-", packages)
            else:
                print(
                    '::warning::No entry of the shader compiler holds a finished package, so each job unpacks every stage. Give "PACKAGE_STEP" of `.github/actions/caches/stages.py` the number of the step "Package" of the pinned compiler.'
                )
        if made:
            self.store(f"{prefix}/{ShaderStages.WHOLE if succeeded else ShaderStages.PART}", used if succeeded else held)
        self.record(state["kind"], state["sources"], state["started"], packages_alone=False, packages_kept=succeeded)

    def mark_needed(self, key: str, made: int) -> None:
        """Leaves the mark that these sources need the stages on the image of the runner, since the finished packages did not spare the job every stage."""
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            mark = Path(temporary) / "mark"
            mark.write_text(f"{made}\n", encoding="utf-8")
            self.bucket.create(mark, key)
        print(
            f'::warning::The finished shader packages that the job restored did not hold every package of its build, and the compiler made {made} stages again. The mark "{key}" makes the next jobs of these shaders restore the stages.'
        )

    def is_package(self, name: str) -> bool:
        """Whether an entry of the compiler holds a finished package, which its first bytes tell."""
        with (self.folder / name).open("rb") as entry:
            packed = entry.read(ShaderStages.FIRST_BLOCK)
        try:
            start = zstd.ZstdDecompressor().decompress(packed, max_length=ShaderStages.ENTRY_START)
        except zstd.ZstdError:
            return False
        step = ShaderStages.LENGTH_BYTES + int.from_bytes(start[: ShaderStages.LENGTH_BYTES], "little")
        return len(start) > step and start[step] == ShaderStages.PACKAGE_STEP

    def store(self, start: str, held: Collection[str]) -> None:
        begun = time.monotonic()
        free = self.free()
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            volumes = self.volumes(held)
            archives = [Path(temporary) / f"stages-{number}{ShaderStages.SUFFIX}" for number in range(1, len(volumes) + 1)]
            written = [self.write(archive, volume) for archive, volume in zip(archives, volumes, strict=True)]
            print(f"The disk of the stages had {free} bytes free before the save and has {self.free()} bytes free with {len(archives)} archives.")

            largest = max(archive.stat().st_size for archive in archives)
            if largest > ShaderStages.BOUND:
                print(
                    f'::warning::An archive of the stages of "{start.split("/")[1]}" takes {largest} bytes, more than the bound of {ShaderStages.BOUND} bytes, the "BOUND" of `.github/actions/caches/stages.py`, so the job uploads nothing. '
                    'Lower the "VOLUME" next to it, which splits the stages into more archives.'
                )
                return

            name = ShaderStages.name(start, written)
            for number, (archive, sizes) in enumerate(zip(archives, written, strict=True), start=1):
                key = ShaderStages.key_of(name, number, len(archives))
                measure = f"{len(sizes)} stages, {sum(sizes.values())} bytes unpacked and {archive.stat().st_size} bytes compressed"
                if self.bucket.create(archive, key):
                    print(f'Saved {measure}, as "{key}", {time.monotonic() - begun:.0f} seconds after the save began.')
                else:
                    print(f'Another job saved the stages "{key}" first, so the bucket keeps that copy.')

    def volumes(self, held: Collection[str]) -> list[dict[str, int]]:
        """The stages of each archive of a set with their sizes unpacked, in the order of the time of their use."""
        unpacked = {name: self.unpacked(name) for name in held}
        count = sum(unpacked.values()) // ShaderStages.VOLUME + 1
        volumes: list[dict[str, int]] = [{} for _ in range(count)]
        for name, size in unpacked.items():
            volumes[zlib.crc32(name.encode()) % count][name] = size
        return volumes

    def write(self, archive: Path, volume: Mapping[str, int]) -> dict[str, int]:
        """Writes the stages unpacked into the archive, straight from memory, and maps each one to its size there."""
        sizes = {}
        damaged = 0
        with tarfile.open(archive, "w:zst", options=dict(ShaderStages.COMPRESSION)) as contents:
            for name in ShaderStages.ordered(volume):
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

    @staticmethod
    def ordered(volume: Mapping[str, int]) -> Iterator[str]:
        """The names of the stages in the order of the archive, which orders each stretch of the time of their use by their size unpacked."""
        stretch: dict[str, int] = {}
        bytes_held = 0
        for name, size in volume.items():
            stretch[name] = size
            bytes_held += size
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
    def name(start: str, written: Iterable[Mapping[str, int]]) -> str:
        """The name of a set, its start with the hash of the names and the sizes of its stages, so two jobs that hold the same stages write the same archives."""
        sizes = sorted(item for volume in written for item in volume.items())
        digest = hashlib.sha256("".join(f"{name} {size}\n" for name, size in sizes).encode()).hexdigest()[:16]
        return f"{start}{digest}"

    @staticmethod
    def set_of(key: str) -> str:
        """The name of the set that an archive belongs to, its key without its number."""
        folder, _, name = key.rpartition("/")
        return f"{folder}/{name.partition('.')[0]}"

    @staticmethod
    def is_whole(name: str, keys: Collection[str]) -> bool:
        """Whether the keys of a set prove that it is whole: they are the ones of a job whose step succeeded, and each archive of the count that they tell is there."""
        return name.rpartition("/")[2].startswith(ShaderStages.WHOLE) and ShaderStages.is_complete(name, keys)

    @staticmethod
    def is_complete(name: str, keys: Collection[str]) -> bool:
        """Whether each archive of the count that the keys of a set tell is there."""
        count = len(keys)
        return set(keys) == {ShaderStages.key_of(name, number, count) for number in range(1, count + 1)}

    @staticmethod
    def key_of(name: str, number: int, count: int) -> str:
        return f"{name}.{number}-of-{count}{ShaderStages.SUFFIX}"

    @staticmethod
    def is_archive(key: str) -> bool:
        """Whether an object of the bucket is an archive of a set, since the script leaves every other object alone."""
        return key.rpartition("/")[2].startswith((ShaderStages.WHOLE, ShaderStages.PART, ShaderStages.PACKAGES)) and key.endswith(ShaderStages.SUFFIX)


if __name__ == "__main__":
    ShaderStages.main()
