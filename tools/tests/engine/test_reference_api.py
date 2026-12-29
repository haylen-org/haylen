from haylen.engine.reference_api import ReferenceApi


class ReferenceApiTest:
    """The page of a Lua module gives the functions, arguments, options, types, defaults and events that apps use, and none of its prose."""

    PAGE = """# 📖 `haylen.weather`

The module `haylen.weather` makes the weather. | A line with a bar.

## Functions

### weather.newCloud(position, options)

Makes a cloud.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rain`, `snow` | number or [Rain](#rain) | `0`, nothing falls | How much falls, `1` at most. |

```lua
### weather.hidden(code)
```

## Cloud

### cloud:burst()

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | number | read-only | The size. |

### Moods

| Event | Fields | When |
| --- | --- | --- |
| `'thunder'` | `loudness`, `place` | It thunders. |

| Message | Cause |
| --- | --- |
| `No cloud.` | None is there. |
"""

    def test_a_page_gives_what_its_headings_and_tables_name(self):
        assert [fact.text.removeprefix("haylen.weather ") for fact in ReferenceApi(ReferenceApiTest.PAGE).facts()] == [
            "module",
            "function weather.newCloud",
            "function weather.newCloud argument 1 position",
            "function weather.newCloud argument 1 position required",
            "function weather.newCloud argument 2 options",
            "function weather.newCloud option rain",
            "function weather.newCloud option rain type number",
            "function weather.newCloud option rain type Rain",
            "function weather.newCloud option rain default 0",
            "function weather.newCloud option snow",
            "function weather.newCloud option snow type number",
            "function weather.newCloud option snow type Rain",
            "function weather.newCloud option snow default 0",
            "function cloud:burst",
            "Cloud",
            "Cloud property size",
            "Cloud property size type number",
            "Cloud property size access read-only",
            "Moods",
            "Moods event 'thunder'",
            "Moods event 'thunder' gives loudness",
            "Moods event 'thunder' gives place",
        ]

    def test_a_page_of_no_module_gives_nothing(self):
        assert list(ReferenceApi("# 📖 The Lua API\n\n| Option | Type |\n| --- | --- |\n| `a` | number |\n").facts()) == []
