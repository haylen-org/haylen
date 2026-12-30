from typing import ClassVar

from haylen.cmake.engine_tree import EngineTree
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.llvm import Llvm


class Fuzzers:
    """Builds the fuzzers of the parsers that read hostile bytes with a Clang that links libFuzzer and runs each one for a while. Each fuzzer keeps the inputs that reached new code in a corpus of its own in the tree, which the next run starts from, and a fuzzer with test files of its format in the repository starts from them too."""

    TARGETS = (
        "haylen-content-fuzzer",
        "haylen-zip-package-fuzzer",
        "haylen-input-fuzzer",
        "haylen-messagepack-fuzzer",
        "haylen-message-framing-fuzzer",
        "haylen-webtransport-wire-fuzzer",
        "haylen-qpack-fuzzer",
        "haylen-http3-wire-fuzzer",
        "haylen-quic-fuzzer",
        "haylen-udp-packet-fuzzer",
        "haylen-lobby-message-fuzzer",
        "haylen-state-packet-fuzzer",
        "haylen-match-replay-fuzzer",
        "haylen-highlight-rules-fuzzer",
        "haylen-placeholder-fuzzer",
        "haylen-image-fuzzer",
        "haylen-exr-fuzzer",
        "haylen-color-lut-fuzzer",
        "haylen-vector-image-fuzzer",
        "haylen-navmesh-fuzzer",
        "haylen-navmesh2d-fuzzer",
        "haylen-ogg-fuzzer",
        "haylen-opus-fuzzer",
        "haylen-vorbis-fuzzer",
        "haylen-sound-fuzzer",
        "haylen-hrtf-fuzzer",
        "haylen-font-fuzzer",
        "haylen-gltf-fuzzer",
        "haylen-behavior-graph-fuzzer",
        "haylen-point-octree-fuzzer",
        "haylen-spz-fuzzer",
        "haylen-bitmap-font-fuzzer",
        "haylen-rich-text-fuzzer",
        "haylen-physics-shape-fuzzer",
        "haylen-physics-query-fuzzer",
        "haylen-portable-state-fuzzer",
        "haylen-shader-package-fuzzer",
        "haylen-code-store-fuzzer",
        "haylen-state-graph-fuzzer",
        "haylen-prefab-fuzzer",
        "haylen-particles3d-fuzzer",
        "haylen-timeline-fuzzer",
        "haylen-vertex-animation-fuzzer",
    )
    # The folders of test files of the repository that seed the corpus of a fuzzer, which libFuzzer reads without writing to them.
    SEEDS: ClassVar[dict[str, tuple[str, ...]]] = {
        "haylen-behavior-graph-fuzzer": ("engine", "tests", "data", "behaviors"),
        "haylen-gltf-fuzzer": ("engine", "tests", "data", "gltf", "content"),
        "haylen-highlight-rules-fuzzer": ("engine", "data", "highlight"),
        "haylen-image-fuzzer": ("engine", "tests", "data", "images"),
        "haylen-opus-fuzzer": ("engine", "tests", "data", "audio"),
        "haylen-particles3d-fuzzer": ("engine", "tests", "data", "particles3d"),
        "haylen-prefab-fuzzer": ("engine", "tests", "data", "prefabs"),
        "haylen-rich-text-fuzzer": ("engine", "tests", "data", "rich-text"),
        "haylen-sound-fuzzer": ("engine", "tests", "data", "audio"),
        "haylen-vorbis-fuzzer": ("engine", "tests", "data", "audio"),
        "haylen-zip-package-fuzzer": ("engine", "tests", "data", "zip-packages"),
    }
    MAXIMUM_LENGTH = 65536
    # No parser needs this much memory at once for an input of that length, so one that asks for more believed a size that the input claims.
    MAXIMUM_ALLOCATION_MEBIBYTES = 256

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, seconds: int, llvm: str | None) -> dict[str, object]:
        clang, clangxx = Llvm.fuzzing_compilers(llvm, self.context.environment)
        tree = EngineTree(self.context, "fuzz")
        # The compilers come from the command, so a tree that another Clang configured starts again from nothing with the Clang that this run names.
        compilers = [f"-DCMAKE_C_COMPILER={clang}", f"-DCMAKE_CXX_COMPILER={clangxx}"]
        tree.ensure(tree.command("Debug", "-G", "Ninja", *compilers, "-DHAYLEN_BUILD_FUZZERS=ON"))
        tree.build(Fuzzers.TARGETS, "Debug")

        for fuzzer in Fuzzers.TARGETS:
            corpus = tree.folder / "corpus" / fuzzer
            corpus.mkdir(parents=True, exist_ok=True)
            self.context.terminal.step(f'Running "{fuzzer}" for {seconds} seconds')
            seeds = [Repository.ROOT.joinpath(*Fuzzers.SEEDS[fuzzer])] if fuzzer in Fuzzers.SEEDS else []
            self.context.process.run(
                [
                    tree.binary(fuzzer),
                    corpus,
                    *seeds,
                    f"-max_total_time={seconds}",
                    f"-max_len={Fuzzers.MAXIMUM_LENGTH}",
                    f"-malloc_limit_mb={Fuzzers.MAXIMUM_ALLOCATION_MEBIBYTES}",
                    "-print_final_stats=1",
                ],
                stream=True,
            )
        self.context.terminal.success(f"The {len(Fuzzers.TARGETS)} fuzzers ran without a crash.")
        return {"tree": str(tree.folder), "fuzzers": list(Fuzzers.TARGETS), "seconds": seconds}
