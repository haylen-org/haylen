import json
from collections.abc import Callable, Mapping

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.served_site import ServedSite
from haylen.engine.web_checks import WebChecks
from haylen.engine.web_start_report import WebStartReport
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.web_site_files import WebSiteFiles
from haylen.platforms.web.web_platform import WebPlatform
from haylen.toolchains.emscripten import Emscripten


class WebAppCheck:
    """Checks that an app starts on the web: its site builds through the build that the pipeline hands the backend, a headless browser that draws through SwiftShader opens the served page with `?graphicsApi=` for WebGPU and WebGL2, or for the one API it is asked for, and the launch arguments of the request in its `argument` parameters, and the driver `engine/tests/web/app-start-check.mjs` follows the start. The check fails on an error that the page throws, an error in its console, such as one that the engine logs, the error screen of the app, a start that the splash reports as failed, or an app that does not log the API it draws through or does not draw its first complete frame within the seconds of `WebStartReport`, an app that quits with a status other than 0, and with `until_quit` an app that does not quit by itself within those seconds, and on a page that loads out of order: a percentage of the splash that goes down or that ends below 100%, a logo that arrives after the runtime and the package start to download, or a splash without a logo that shows an image or no bar."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        api = request.graphics_api
        if api is not None and api not in WebPlatform.GRAPHICS_APIS:
            raise UnsupportedTargetError(f'The pages of the web draw through "{WebPlatform.GRAPHICS_APIS[0]}" or "{WebPlatform.GRAPHICS_APIS[1]}", not "{api}".')
        if request.device is not None:
            raise UnsupportedTargetError('The start check of the web opens its pages in a headless browser of this machine, so it takes no "--device".')

        product = build(None)
        configuration = request.product.configuration.value
        name = product.prepared.product.app.name
        config = json.loads((product.path / WebSiteFiles.CONFIG).read_text(encoding="utf-8"))
        apis = [api] if api else list(WebPlatform.GRAPHICS_APIS)
        log = {}
        with ServedSite(product.path) as served:
            for each in apis:
                self.context.terminal.step(f'Opening the page of "{name}" in the "{configuration}" configuration on "{each}" in a headless browser')
                headless = HeadlessBrowser(self.context, HeadlessBrowser.software_gpu(), f'the start check of "{name}"')
                with headless as debugging:
                    address = served.page(WebChecks.query(each, *LaunchRequest.address_parameters(request.arguments)))
                    mode = ["untilQuit"] if request.until_quit else []
                    command = [Emscripten.node(), WebChecks.DRIVERS / WebStartReport.DRIVER, str(debugging), address, str(WebStartReport.START_SECONDS), *mode]
                    output = self.context.process.capture(command, seconds=WebStartReport.START_SECONDS + HeadlessBrowser.DRIVER_SECONDS)
                report = json.loads(output)
                report["browser"] = headless.last_lines
                page = f'The page of "{name}" on "{each}"'
                log[each] = [entry["text"] for entry in report["log"]]
                WebStartReport.check(report, each, page, until_quit=request.until_quit)
                WebStartReport.check_loading(report, config, page)
                self.context.terminal.success(f'The page of "{name}" started the app, which drew its first frames through "{each}" without an error after a splash that loaded in order.')
        return {"app": str(request.product.app_folder), "configuration": configuration, "graphicsApis": apis, "site": str(product.path), "log": log}
