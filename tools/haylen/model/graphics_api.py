class GraphicsApi:
    """The names of the graphics APIs that the engine draws through, the ones of `core::EnumNames<gpu::Device::Api>` that a command or a backend names, which every option of the commands that names a graphics API takes."""

    NAMES = ("metal", "direct3D12", "direct3D11", "vulkan", "openGl", "openGlEs", "webGpu", "webGl2")
    # The graphics APIs of the pages of the web, in the order that a page tries them.
    WEB = ("webGpu", "webGl2")
