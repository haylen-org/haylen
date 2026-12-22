from haylen.core.errors.build_error import BuildError


class ShaderError(BuildError):
    """A shader of an app or a plugin that does not compile, with the package path of its source, the line of the first problem that the compiler found in that source, or 0 when the problem belongs to no line of it, and that problem in one sentence, which the development server hands the app for its error screen."""

    code = "shaderFailed"

    def __init__(self, message: str, *, path: str, line: int, problem: str, details: str = "") -> None:
        super().__init__(message, details=details)
        self.path = path
        self.line = line
        self.problem = problem
