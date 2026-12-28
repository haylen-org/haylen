"""Writes the four courses into `content/courses/`: for each one the model that people see, the surfaces that the marble and the camera touch, and the data that the game reads. Run it from the repository with `uv run samples/cpp/marble-isles/tools/write-courses.py`. The same run always writes the same files."""

from pathlib import Path

from course_builder import CourseBuilder
from course_plans import CoursePlans


class WriteCourses:
    """Writes the files of every course."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "courses"

    @staticmethod
    def main() -> None:
        WriteCourses.FOLDER.mkdir(parents=True, exist_ok=True)
        for name in CoursePlans.COURSES:
            CourseBuilder(name).write(WriteCourses.FOLDER)


if __name__ == "__main__":
    WriteCourses.main()
