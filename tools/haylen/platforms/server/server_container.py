import shutil

from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.package_request import PackageRequest
from haylen.platforms.server.server_project import ServerProject
from haylen.toolchains.path_tool import PathTool


class ServerContainer:
    """The package format `container`, which builds the container image of the installed Release build of a Linux server with Docker, from the `Dockerfile` of the project of the server and a build folder that holds the server under `server/`. The image takes the processor of this machine, so a machine of each processor builds its image, and its tag is the executable of the server with the version of the app."""

    FORMAT = "container"
    DOCKER = PathTool("docker", "Install Docker from `https://docs.docker.com/get-docker/`, which builds the container image of the server.")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        if request.options:
            names = ", ".join(f'"{name}"' for name in sorted(request.options))
            raise InvalidOptionError(f'The format "{ServerContainer.FORMAT}" takes no options, and the command names {names}.')
        resolved = product.prepared.product
        if resolved.platform != "linux":
            raise UnsupportedTargetError(f'A container image holds a Linux server, and this server runs on "{resolved.platform}". Package it on a Linux machine.')
        docker = ServerContainer.DOCKER.require()

        executable = ServerProject.executable(resolved)
        folder = request.output / f"{executable}-container"
        Folders.remove(folder)
        shutil.copytree(product.path, folder / "server", symlinks=True)
        shutil.copy2(product.prepared.project / ServerProject.DOCKERFILE, folder / ServerProject.DOCKERFILE)

        tag = f"{executable}:{resolved.app.version}"
        self.context.terminal.step(f'Building the container image "{tag}" from `{Repository.shown(folder)}`')
        self.context.process.run([docker, "build", "--tag", tag, folder], stream=True)
        return (tag, str(folder))
