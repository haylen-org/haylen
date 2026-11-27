from haylen.core.errors.haylen_error import HaylenError


class DamagedFileError(HaylenError):
    """A file that a reader of the tools refuses, since it is damaged or in a form that the reader does not read, such as a WebAssembly module, a source map, a Java class file or a PNG image. A reader that knows which file it reads names it, and the command that read the file says how to make it again."""

    code = "damagedFile"
