from haylen.core.errors.haylen_error import HaylenError


class FileAccessError(HaylenError):
    """A file or a folder that the system does not let a command read or write, such as one that is missing, belongs to someone else or lies on a full disk."""

    code = "fileAccess"

    @staticmethod
    def of(error: OSError) -> FileAccessError:
        """The error that says to a person what the system answered."""
        reason = error.strerror or str(error)
        if error.filename is None:
            return FileAccessError(f"The system refused what the command asked for: {reason}.")
        return FileAccessError(f"The system refused access to `{error.filename}`: {reason}. Check that the path is right, that you may change it and that the disk has room.")
