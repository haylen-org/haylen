import tempfile
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.shaders.hlsl_bytecode import HlslBytecode
from haylen.shaders.variant_set import VariantSet
from haylen.toolchains.shader_compiler import ShaderCompiler


class Direct3DShaders:
    """Compiles the HLSL of the shaders of the engine with the compiler of Direct3D, which only Windows holds and which refuses code that every other compiler takes, such as a loop whose end it cannot follow. A Release build compiles its embedded shaders with it and a release of an app those of 3D, so without this check a refusal shows first when somebody ships. The shaders of 3D compile a small set of variants that still draws with each of their features."""

    SHADERS = Repository.ENGINE / "shaders"
    LIBRARY = SHADERS / "include"
    LANGUAGE = "hlsl5"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self) -> dict[str, object]:
        if Host.system() != HlslBytecode.SYSTEM:
            raise UnsupportedTargetError(f'Only Windows holds the compiler of Direct3D, and this machine runs "{Host.system()}". Run "haylen engine test --shaders" on Windows.')

        sources = Direct3DShaders.sources()
        self.context.terminal.step(f"Compiling the HLSL of {len(sources)} shaders with the compiler of Direct3D")
        with tempfile.TemporaryDirectory() as folder:
            refused = [name for source in sources if (name := self.refusal(source, Path(folder)))]
        if refused:
            names = ", ".join(f'"{name}"' for name in refused)
            raise BuildError(f"The compiler of Direct3D refuses {len(refused)} of {len(sources)} shaders, {names}. The output above names the line of each one.")

        self.context.terminal.success("The compiler of Direct3D takes every shader of the engine.")
        return {"shaders": len(sources)}

    @staticmethod
    def sources() -> list[Path]:
        """The sources that become shader packages, besides the shader library that they include."""
        return sorted(source for source in Direct3DShaders.SHADERS.rglob("*.glsl") if not source.is_relative_to(Direct3DShaders.LIBRARY))

    def refusal(self, source: Path, folder: Path) -> str | None:
        """The name of a source that does not compile, or nothing for one that does, so one refusal hides no other."""
        name = source.relative_to(Direct3DShaders.SHADERS).with_suffix("").as_posix()
        chosen = folder / source.name
        chosen.write_text(VariantSet(source.read_text(encoding="utf-8")).text(), encoding="utf-8", newline="\n")
        package = folder / f"{source.stem}{HlslBytecode.SUFFIX}"
        compiler = ShaderCompiler.path(self.context)
        includes = [part for include in (Direct3DShaders.LIBRARY, source.parent) for part in ("--include", include)]
        try:
            self.context.process.run([compiler, chosen, "--output", package, *includes, "--target", Direct3DShaders.LANGUAGE, "--without", VariantSet.STEREO])
            self.context.process.run([compiler, package, "--output", package, "--hlsl-bytecode"])
        except BuildError as error:
            self.context.terminal.warning(f'The shader "{name}" does not compile. {error}')
            return name
        return None
