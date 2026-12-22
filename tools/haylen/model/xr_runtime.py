class XrRuntime:
    """The names of the XR runtimes that the engine compiles, the ones that `haylen.xr` reports, which the slices of an SDK record: `inline` and `simulator` of every window, `openXr` of Windows, Linux and Android, `compositorServices` of visionOS and `webXr` of the web."""

    INLINE = "inline"
    SIMULATOR = "simulator"
    OPEN_XR = "openXr"
    COMPOSITOR_SERVICES = "compositorServices"
    WEB_XR = "webXr"
    # The runtimes of every slice, which draw into the window of the app.
    WINDOW = (INLINE, SIMULATOR)
