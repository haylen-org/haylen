import ctypes
import subprocess


class XDisplay:
    """The X11 display that the UI tests of Linux run on. The mouse and the keys go through the extension XTEST, which the server treats as the input of a person, and the pixels of a window come from the screen as the person sees it."""

    MOTION_SCREEN = -1
    LEFT_BUTTON = 1
    # The buttons that a wheel presses for each notch, as X11 numbers them.
    WHEEL_UP = 4
    WHEEL_DOWN = 5
    ALL_PLANES = -1
    Z_PIXMAP = 2
    BYTES_PER_PIXEL = 4
    LAYOUT_SECONDS = 30

    class Image(ctypes.Structure):
        """The start of the record `XImage`, whose later fields the tests do not read."""

        _fields_ = (
            ("width", ctypes.c_int),
            ("height", ctypes.c_int),
            ("xoffset", ctypes.c_int),
            ("format", ctypes.c_int),
            ("data", ctypes.c_void_p),
            ("byte_order", ctypes.c_int),
            ("bitmap_unit", ctypes.c_int),
            ("bitmap_bit_order", ctypes.c_int),
            ("bitmap_pad", ctypes.c_int),
            ("depth", ctypes.c_int),
            ("bytes_per_line", ctypes.c_int),
            ("bits_per_pixel", ctypes.c_int),
        )

    def __init__(self) -> None:
        self.x11 = ctypes.CDLL("libX11.so.6")
        self.xtst = ctypes.CDLL("libXtst.so.6")
        self.declare()
        self.display = self.open()

    def declare(self) -> None:
        """Gives the functions of X11 that the tests call the types of their arguments, so pointers and resource ids keep their 64 bits."""
        x11, xtst = self.x11, self.xtst
        x11.XOpenDisplay.argtypes = (ctypes.c_char_p,)
        x11.XOpenDisplay.restype = ctypes.c_void_p
        x11.XCloseDisplay.argtypes = (ctypes.c_void_p,)
        x11.XSync.argtypes = (ctypes.c_void_p, ctypes.c_int)
        x11.XDefaultRootWindow.argtypes = (ctypes.c_void_p,)
        x11.XDefaultRootWindow.restype = ctypes.c_ulong
        x11.XStringToKeysym.argtypes = (ctypes.c_char_p,)
        x11.XStringToKeysym.restype = ctypes.c_ulong
        x11.XKeysymToKeycode.argtypes = (ctypes.c_void_p, ctypes.c_ulong)
        x11.XKeysymToKeycode.restype = ctypes.c_ubyte
        x11.XGetImage.argtypes = (ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int, ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_int)
        x11.XGetImage.restype = ctypes.POINTER(XDisplay.Image)
        x11.XDestroyImage.argtypes = (ctypes.POINTER(XDisplay.Image),)
        x11.XInternAtom.argtypes = (ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int)
        x11.XInternAtom.restype = ctypes.c_ulong
        x11.XGetSelectionOwner.argtypes = (ctypes.c_void_p, ctypes.c_ulong)
        x11.XGetSelectionOwner.restype = ctypes.c_ulong
        xtst.XTestFakeMotionEvent.argtypes = (ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong)
        xtst.XTestFakeButtonEvent.argtypes = (ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong)
        xtst.XTestFakeKeyEvent.argtypes = (ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong)

    def open(self) -> int:
        """A connection to the display that the environment names."""
        display = self.x11.XOpenDisplay(None)
        assert display, "The UI tests found no X11 display to drive the app on."
        return display

    def close(self) -> None:
        self.x11.XCloseDisplay(self.display)

    def use_layout(self, layout: str) -> None:
        """Gives the keyboard of the display the layout with the name of X11, such as "br". A connection keeps the keys of the layout that it read first, so the display opens again, and the old connection closes last, since the X server goes back to its first layout once nothing is connected to it."""
        changed = subprocess.run(["setxkbmap", layout], capture_output=True, text=True, timeout=XDisplay.LAYOUT_SECONDS)
        assert changed.returncode == 0, f'The display does not take the keyboard layout "{layout}": {changed.stderr.strip()}'
        previous = self.display
        self.display = self.open()
        self.x11.XCloseDisplay(previous)

    def has_input_method(self, name: str) -> bool:
        """Whether an input method with the name takes the keys of the apps of the display, which it tells by owning the selection of XIM with that name."""
        selection = self.x11.XInternAtom(self.display, f"@server={name}".encode("ascii"), 0)
        return self.x11.XGetSelectionOwner(self.display, selection) != 0

    def move(self, x: int, y: int) -> None:
        """Moves the mouse to a point of the screen."""
        self.xtst.XTestFakeMotionEvent(self.display, XDisplay.MOTION_SCREEN, x, y, 0)
        self.x11.XSync(self.display, 0)

    def press_button(self, button: int) -> None:
        """Presses a button of the mouse and lets it go."""
        for down in (1, 0):
            self.xtst.XTestFakeButtonEvent(self.display, button, down, 0)
            self.x11.XSync(self.display, 0)

    def key(self, name: str, down: bool) -> None:
        """Presses the key with the name of X11, such as "a", "Return" or "Control_L", or lets it go."""
        code = self.x11.XKeysymToKeycode(self.display, self.x11.XStringToKeysym(name.encode("ascii")))
        assert code, f'The keyboard of the display has no key "{name}".'
        self.xtst.XTestFakeKeyEvent(self.display, code, int(down), 0)
        self.x11.XSync(self.display, 0)

    def pixels(self, left: int, top: int, width: int, height: int) -> bytes:
        """The pixels of an area of the screen, each as blue, green, red and an unused byte."""
        image = self.x11.XGetImage(self.display, self.x11.XDefaultRootWindow(self.display), left, top, width, height, ctypes.c_ulong(XDisplay.ALL_PLANES).value, XDisplay.Z_PIXMAP)
        assert image, "The screen gives no picture of the window of the app."
        try:
            content = image.contents
            assert content.bits_per_pixel == XDisplay.BYTES_PER_PIXEL * 8, f"The screen has {content.bits_per_pixel} bits in each pixel, and the pictures of the tests take 32."
            return b"".join(ctypes.string_at(content.data + row * content.bytes_per_line, width * XDisplay.BYTES_PER_PIXEL) for row in range(height))
        finally:
            self.x11.XDestroyImage(image)
