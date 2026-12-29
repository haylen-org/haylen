# 📖 `haylen.localization`

The module `haylen.localization` translates the texts of an app, so it can ship in several languages and switch between them while it runs. It also writes numbers, dates and lists the way each language writes them. Use it for every text that the player reads.

```lua
local localization = require('haylen.localization')
```

## Functions

### How translation works

The module keeps a catalog of texts. Each language adds a table that maps keys, such as `menu.play`, to texts. The app asks for a key with `localization.text`, and the catalog answers with the text of the current language. The [localization guide](../core/localization.md) explains the whole system, from the files to the languages of each platform.

The current language follows the languages that the person prefers on the device, which [`system.languages()`](system.md#systemlanguages) lists, until the app picks one with [`localization.setLanguage`](#localizationsetlanguagetag). Either way it is the added language closest to what is wanted, in the order that [choosing the language](#choosing-the-language) describes, or the fallback language when none is close. The first language added is the fallback language until the app names another.

A key that the current language lacks comes from the fallback language. A key that both lack comes back unchanged, so a missing translation shows its key on the screen.

GUIs of [`haylen.ui`](ui.md) translate any text given as `{key = 'menu.play'}` or `{key = 'hud.day', arguments = {day = 3}}` through this module, every time they draw it. So a change of language shows at once, whether the app or the system made it.

Every language tag may be written with `-` or `_` and in any case, such as `pt-BR`, `pt_BR` or `PT_br`. The module keeps it in its canonical form, as [`localization.normalizeTag`](#localizationnormalizetagtag) writes it, and returns it that way.

### Language tables

A language table maps keys to texts. Nested tables become dotted keys, so the table below defines `menu.play`, `menu.quit`, `hud.day` and `hud.wood`. A text may hold placeholders such as `{day}`, which [`localization.text`](#localizationtextkey-arguments) fills.

```json
{
  "menu": {"play": "Play", "quit": "Quit"},
  "hud": {
    "day": "Day {day}",
    "wood": {"zero": "No wood", "one": "{count} log", "other": "{count} logs"}
  }
}
```

A table is a plural form, such as `hud.wood` above, when its keys are only plural categories and its values are all texts. The categories are `zero`, `one`, `two`, `few`, `many` and `other`, and `other` must be there. Any other table is a group of entries. Any value that is not a text, a plural form or a group, such as a number, a boolean or a list, raises `The key "<key>" of the table of "localization.addTexts" needs a text, a plural form or a group of entries, not <value>.`, and a file names itself instead, such as `The key "<key>" of "locale/en.json" needs ...`.

A language that reads right to left declares it with `"@direction": "rightToLeft"` at the top of its table. The default is `"leftToRight"`. This key holds no text. The function [`localization.direction`](#localizationdirectionlanguage) returns it, and a UI that follows the language with [`ui.setDirection('auto')`](ui.md#uisetdirectiondirection) mirrors its layout when the language becomes current. Any other value raises `The key "@direction" of the table of "localization.addTexts" needs "leftToRight" or "rightToLeft", not <value>.`.

```json
{
  "@direction": "rightToLeft",
  "menu": {"play": "العب", "quit": "خروج"}
}
```

The usual layout keeps one JSON file per language in a folder of the content, named after its language tag, such as `locale/en.json` and `locale/pt-BR.json`. The section `localization` of [`haylen.json`](../reference/haylen-json.md#localization) loads that folder before any Lua runs, and [`localization.loadFolder`](#localizationloadfolderfolder) loads any other folder. A folder that downloads when the app asks for it, such as the dialogue of an expansion that a rule of `content.delivery` delivers on demand, loads with [`localization.loadFolderAsync`](#localizationloadfolderasyncfolder-options).

```json
{
    "localization": {"folder": "locale", "fallback": "en"}
}
```

### Languages

#### localization.loadFolder(folder)

Adds every `.json` file under `folder` of the content, subfolders included, as the language that its file is named after. So `locale/pt-BR.json` and `locale/pt_BR.json` both add the language `pt-BR`. Returns the list of languages in their canonical form, in the order of the sorted file paths. Other files are ignored. Each file loads as an asset of the type [`catalog`](assets.md#asset-types), so a changed file reloads its texts in development.

A synchronous load never waits for a download. So a file of the folder that is not on the device yet raises `The localization file "<path>" is not on the device yet, since it downloads when the app asks for it. Load its folder with "localization.loadFolderAsync", which brings it first.`, before any file of the folder is added. A file that is not valid JSON raises `The file "<path>" is not valid JSON.` with the line and the column of the mistake. A file whose name is no language tag raises `The localization file "<path>" is not named after a language tag. Name it after its language, such as "en.json", "pt-BR.json" or "pt_BR.json".`. A table with a wrong entry raises the errors of [`localization.addTexts`](#localizationaddtextslanguage-texts-options), and no file of the folder joins the catalog.

In development, a saved change to a file of a loaded folder adds the file again, so `localization.text` returns its new texts at once. The folder of `haylen.json` counts as loaded. A text that the file no longer has goes too. A file that fails while an editor still writes it waits for the next save, with a warning in the log. The [Lua guide](../core/lua.md#hot-reload) explains hot reload.

```lua
local localization = require('haylen.localization')

local languages = localization.loadFolder('dialogue')
print('Loaded ' .. table.concat(languages, ', ') .. '.')
```

#### localization.loadFolderAsync(folder, options)

Loads a folder like [`localization.loadFolder`](#localizationloadfolderfolder), but first brings the files that are not on the device, as [`haylen.content`](content.md) brings assets, and returns a promise. The promise resolves with the list of languages once every file is added. A download that fails, or a file that `localization.loadFolder` refuses, rejects the promise with its message and the code of [`assets.loadAsync`](assets.md#assetsloadasyncpath-type-options), such as `download`, and no file of the folder joins the catalog. A folder whose files are all on the device loads in the next frame.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "localization.loadFolderAsync" was cancelled.`, while the files of the folder still come down to the device and their languages still load.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local localization = require('haylen.localization')
local log = require('haylen.log')

async.spawn(function()
    local languages, message = localization.loadFolderAsync('expansion/dialogue'):await()
    if not languages then
        log.error('The dialogue did not load: ' .. message)
        return
    end
    log.info('The dialogue speaks ' .. table.concat(languages, ', ') .. '.')
end)
```

#### localization.addTexts(language, texts, options)

Adds the table `texts` for `language`, a language tag in any form, and returns a [`Connection`](events.md) whose `disconnect` removes them. When the language already has texts, the new ones lie over them, key by key, and the ones under them show again once the new ones leave, so a mod or an expansion takes its texts back whole. A later table without `@direction` keeps the direction that the language already declared. A table with a wrong entry changes nothing. A language that is closer to the wanted one than the current language becomes current at once, and a language leaves the catalog with the last of its texts.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the owner of the code that runs | The owner whose end removes the texts. |

- An empty language raises `A localization table needs a language.`.
- A language that is no language tag raises the error of [`localization.normalizeTag`](#localizationnormalizetagtag).
- A table whose keys are not all strings, such as a list, raises `A table that a value holds is a list with the keys 1 to its length or a map with string keys, not a mix of both.`.
- A table whose groups nest more than 32 levels deep, counting the keys of the table itself as the first level, raises `The key "<key>" of the table of "localization.addTexts" nests deeper than 32 levels.`.

```lua
local localization = require('haylen.localization')

localization.addTexts('en', {menu = {play = 'Play', quit = 'Quit'}})
localization.addTexts('fr', {menu = {play = 'Jouer', quit = 'Quitter'}})
localization.addTexts('en', {menu = {settings = 'Settings'}})
```

#### localization.languages()

Returns the list of every language added, in the order in which each was first added. The folder of `haylen.json` adds its languages first, in the order of their file names.

```lua
local localization = require('haylen.localization')

for _, language in ipairs(localization.languages()) do
    print(language)
end
```

#### localization.direction(language)

Returns `'rightToLeft'` when `language` declares with `@direction` that it reads right to left, and `'leftToRight'` otherwise. Without `language`, it answers for the current language.

The letters of a text decide the direction of the text itself. The direction of a language decides the layout of a UI around the text. A language that was never added raises `No localization table was added for "<language>".`. A call without `language` before any language is added has no language to answer for, so it raises the error of [`localization.normalizeTag`](#localizationnormalizetagtag) for the empty current language.

```lua
local localization = require('haylen.localization')

localization.addTexts('en', {hello = 'Hello'})
localization.addTexts('ar', {['@direction'] = 'rightToLeft', hello = 'مرحبا'})
print(localization.direction(), localization.direction('ar')) -- leftToRight rightToLeft
```

### Choosing the language

The current language is the added language closest to what is wanted. While the app follows the system, what is wanted is each language of [`system.languages()`](system.md#systemlanguages) in turn, most preferred first, and the first one with a close language wins. Once the app picks a language with `localization.setLanguage`, what is wanted is that language alone, and it stays wanted when the system changes or the app adds languages. For each wanted tag the engine tries these steps in order:

1. The same tag, so `pt-BR` finds `pt-BR`.
2. The tag without its last subtag, again and again, so `zh-Hans-CN` finds `zh-Hans` and then `zh`, and `pt-BR` finds `pt`. A tag without a script whose region decides it takes that script first, so `zh-TW`, `zh-HK` and `zh-MO` look for `zh-Hant`, and `zh-CN` and `zh-SG` for `zh-Hans`.
3. Another region of the same language, the first one added, so `pt-PT` finds `pt-BR` and `es` finds `es-MX`. A tag with a script, written or decided by its region, only matches languages without a script or with the same one, so `zh-Hant-HK` and `zh-HK` find `zh-Hant-TW` but never `zh-Hans`, and they find `zh-TW` among `zh-CN` and `zh-TW`.

When no wanted tag finds a language, the current language is the fallback language, which is the first language added until [`localization.setFallback`](#localizationsetfallbacklanguage) or `haylen.json` names another. The event [`languageChanged`](#events) tells the app of every change of the current language.

#### localization.setLanguage(tag)

Picks the language of the app, so the current language stops following the system. The tag may be any language tag, and the current language becomes the added language closest to it, or the fallback language. So `localization.setLanguage('pt_PT')` makes `pt-BR` current in an app that has only `pt-BR` and `en`. The choice stays while languages are added, and a language added later that is closer takes over. A text that is no language tag raises the error of [`localization.normalizeTag`](#localizationnormalizetagtag).

```lua
local localization = require('haylen.localization')
local preferences = require('haylen.preferences')

local chosen = preferences.get('game.language')
if chosen then
    localization.setLanguage(chosen)
end
```

#### localization.followSystem()

Lets the current language follow the languages of the system again, after a call of `localization.setLanguage`. Every app starts this way, unless the field `localization.language` of `haylen.json` names a language.

```lua
local localization = require('haylen.localization')
local preferences = require('haylen.preferences')

-- The player picked "Same as the device" in the settings.
preferences.remove('game.language')
localization.followSystem()
```

#### localization.followingSystem()

Returns `true` while the current language follows the languages of the system, and `false` once the app picked one.

```lua
local localization = require('haylen.localization')

print(localization.followingSystem() and 'The language follows the device.' or 'The player picked the language.')
```

#### localization.language()

Returns the current language, or an empty string before any language is added.

```lua
local localization = require('haylen.localization')

print('The language is ' .. localization.language() .. '.')
```

#### localization.setFallback(language)

Makes `language` the fallback language, which gives the keys that the current language lacks and becomes current when no added language is close to the one wanted. A language that was never added raises `No localization table was added for "<language>".`.

```lua
local localization = require('haylen.localization')

localization.addTexts('en', {menu = {play = 'Play'}})
localization.addTexts('pt-BR', {menu = {play = 'Jogar'}})
localization.setFallback('en')
```

#### localization.fallback()

Returns the fallback language, or an empty string before any language is added.

```lua
local localization = require('haylen.localization')

print('The fallback is ' .. localization.fallback() .. '.')
```

#### localization.findBestMatch(tag)

Returns the added language closest to `tag` by the three steps of [choosing the language](#choosing-the-language), or `nil` when none matches. It never returns the fallback language for a tag that matches nothing. A text that is no language tag raises the error of [`localization.normalizeTag`](#localizationnormalizetagtag).

```lua
local localization = require('haylen.localization')

localization.addTexts('en', {})
localization.addTexts('pt-BR', {})
print(localization.findBestMatch('pt_PT'), localization.findBestMatch('de')) -- pt-BR nil
```

#### localization.normalizeTag(tag)

Returns `tag` in the canonical form of BCP 47 language tags: the language in lowercase, the script with a capital, the region in uppercase and the variants in lowercase. So `pt_br` is `pt-BR` and `ZH_hans_cn` is `zh-Hans-CN`. A tag takes `-` or `_` between its subtags.

- The language is two or three letters, such as `en` or `fil`.
- A script of four letters may follow, such as `Hans`.
- A region of two letters or three digits may follow, such as `BR` or `419`.
- Variants may follow, such as `valencia` or `1901`.
- A subtag of one letter starts extensions or private use, such as the `-u-mu-celsius` that Android adds for the units the person prefers. They name no language, so the canonical form leaves them out, and `en-US-u-mu-celsius` is `en-US`.

Any other text raises `The language tag "<tag>" is not valid. Write a language such as "en", with a script or a region where it needs one, such as "zh-Hans", "pt-BR" or "pt_BR".`.

```lua
local localization = require('haylen.localization')

print(localization.normalizeTag('PT_br')) -- pt-BR
```

### Texts

#### localization.text(key, arguments)

Returns the translated text of `key`, or `key` itself when neither the current nor the fallback language has it. The table `arguments` is optional, and arguments given as a list raise `The arguments of a text are a table of their names, such as {name = 'Ana'}, or nothing.`.

Placeholders work this way:

- A placeholder `{name}` takes the value of the argument `name`.
- A placeholder without a matching argument stays in the text as it is.
- The pairs `{{` and `}}` give single braces.
- Strings print as they are, and whole numbers print without decimals.
- Other numbers print as JSON numbers, such as `2.5`, and booleans print as `true` or `false`.
- A table prints as JSON text.

For a plural form, the argument `count` picks the text. The rules of plurals of the language that holds the form decide the category, as [`localization.pluralCategory`](#localizationpluralcategorycount-options) returns it. So Russian picks `one` for 21, `few` for 3 and `many` for 5. A `zero` text takes a count of 0, whatever the rules say. A category that the form lacks falls back to `other`, and so does a missing `count`. The argument `ordinal = true` picks the text by the ordinal rules instead, for ranks such as `1st`, `2nd` and `3rd`, and then a `zero` text gets no special case.

```lua
local graphics2d = require('haylen.graphics2d')
local localization = require('haylen.localization')
local scene = require('haylen.scene')

localization.addTexts('en', {
    hud = {day = 'Day {day}', wood = {zero = 'No wood', one = '{count} log', other = '{count} logs'}},
    place = {one = '{count}st', two = '{count}nd', few = '{count}rd', other = '{count}th'},
    hint = 'Use {{ and }} for braces.',
})

print(localization.text('place', {count = 22, ordinal = true})) -- 22nd

scene.push({
    enter = function(self)
        self.day = 3
        self.wood = 1
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, localization.text('hud.day', {day = self.day}), 20, 20)
        graphics2d.drawText(nil, localization.text('hud.wood', {count = self.wood}), 20, 60)
        graphics2d.drawText(nil, localization.text('hint'), 20, 100)
    end,
})
```

#### localization.has(key)

Returns `true` when the current or the fallback language has a text or a plural form for `key`. A group, such as `menu`, is not a key.

```lua
local localization = require('haylen.localization')

localization.addTexts('en', {tutorial = {jump = 'Press {button} to jump.'}})
if localization.has('tutorial.jump') then
    print(localization.text('tutorial.jump', {button = 'Space'}))
end
```

#### localization.format(text, arguments)

Fills the placeholders of `text`, a text that is not a key of the catalog. Use it for a text written in the code or in a data file before it is translated. It fills the placeholders the same way as [`localization.text`](#localizationtextkey-arguments). The text never goes through the catalog, so it shows without the pseudo translation. Arguments given as a list raise `The arguments of a text are a table of their names, such as {name = 'Ana'}, or nothing.`.

```lua
local localization = require('haylen.localization')

print(localization.format('Wave {wave} of {waves}.', {wave = 2, waves = 5})) -- Wave 2 of 5.
```

#### localization.setPseudo(enabled)

Turns every text of the catalog into a pseudo translation while `enabled` is `true`. Use it to test the layout of the app before you translate it.

- The letters take accents, such as `á` for `a`.
- The text grows by a third with dots and sits between guillemets, such as `« Pláý .. »`.
- Placeholders such as `{name}` and the tags of rich text stay as they are.

So a label that cuts its text, a button that grows past its space and a font that lacks an accented letter show at once. A text without guillemets never went through the catalog. Every GUI shows the change on its next frame.

```lua
local localization = require('haylen.localization')

localization.addTexts('en', {menu = {play = 'Play'}})
localization.setPseudo(true)
print(localization.text('menu.play')) -- « Pláý .. »
```

#### localization.pseudo()

Returns `true` while the catalog gives pseudo translations.

```lua
local localization = require('haylen.localization')

if localization.pseudo() then
    print('The texts are pseudo translations.')
end
```

#### localization.assetPath(path)

Returns the path of the asset `path` for the current language. So voiced lines and pictures with text can come in each language, with a common fallback. It tries these paths in order and returns the first that the package holds:

1. The path `i18n/<language>/<path>` of the current language, such as `i18n/pt-BR/voice/intro.ogg`.
2. The same path for the tag without its last subtag, again and again, such as `i18n/pt/voice/intro.ogg` for `pt-BR`.
3. The path itself.

The folders under `i18n` take the canonical form of their language, such as `pt-BR`.

```lua
local assets = require('haylen.assets')
local localization = require('haylen.localization')

local intro = assets.load(localization.assetPath('voice/intro.ogg'))
```

### Plurals, numbers, dates and lists

These functions follow the current language, or the language of the option `language`, a language tag in any form, such as `pt-BR`, `pt_BR` or `PT_br`. A `language` that is no language tag raises the error of [`localization.normalizeTag`](#localizationnormalizetagtag). An unknown option raises `Unknown option "<key>".`.

The system of the device writes the numbers, dates and lists, with the marks and the words that it knows for the language, through the formatter that the [guide](../core/localization.md#the-formatter-of-each-platform) describes. So the text of one language can differ a little between platforms, such as the space before a percent sign. A tag that the system does not know takes the data of its base language, so `pt-BR` uses `pt` where the system has no `pt-BR`, and a language that the system lacks whole, or no language at all, uses English. A platform without a formatter raises `This platform has no formatter of numbers, dates and lists, so the app adds a plugin that provides one.`, and a system that fails to write a text raises a sentence that names the system and the language.

#### localization.pluralCategory(count, options)

Returns the plural category of `count`: `'zero'`, `'one'`, `'two'`, `'few'`, `'many'` or `'other'`. The rules of plurals of the language pick it. The option `ordinal = true` picks it by the ordinal rules instead, for ranks such as `1st` and `2nd`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `ordinal` | boolean | `false` | Whether to use the ordinal rules. |
| `language` | string | the current language | The language whose rules to use. |

The rules are those of the Unicode CLDR, which cover every language that the CLDR knows, more than two hundred. A tag without rules of its own takes those of its language, so `pt-BR` takes the rules of `pt`, which give `one` to 0 and 1, while Portuguese of Portugal, `pt-PT`, has its own and gives `one` to 1 alone. Many languages use `other` for every count, such as Japanese, Chinese and Korean, and more of them, such as German, for every rank. A language that the CLDR does not know uses `other` too, unless [`localization.addPluralRules`](#localizationaddpluralruleslanguage-rules-options) adds its rules.

```lua
local localization = require('haylen.localization')

print(localization.pluralCategory(3, {language = 'ru'})) -- few
print(localization.pluralCategory(22, {ordinal = true, language = 'en'})) -- two
```

#### localization.addPluralRules(language, rules, options)

Adds the plural rules of a language and returns a [`Connection`](events.md) whose `disconnect` removes them. The rules pick the plural forms of the texts of the language in place of the rules of the engine, and those of every language under it without rules of its own, so rules of `pt` also serve `pt-BR`. Rules added later answer first. The table `rules` holds two methods, `select(self, count)` for a count of things and `selectOrdinal(self, count)` for a rank, and each returns a plural category: `'zero'`, `'one'`, `'two'`, `'few'`, `'many'` or `'other'`. A language without ordinal forms returns `'other'` from `selectOrdinal`. The texts and [`localization.pluralCategory`](#localizationpluralcategorycount-options) take the rules at once, and the rules leave with their owner.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the owner of the code that runs | The owner whose end removes the rules. |

```lua
local localization = require('haylen.localization')

-- The invented language of a game world, whose words for three, six and nine things take their own form.
localization.addTexts('tlh', {stars = {few = '{count} stars of a cluster', other = '{count} stars'}})
localization.addPluralRules('tlh', {
    select = function(self, count)
        return count % 3 == 0 and 'few' or 'other'
    end,
    selectOrdinal = function(self, count)
        return 'other'
    end,
}, {owner = self})
```

#### localization.formatNumber(value, options)

Writes the number `value` with the decimal mark, the grouping and the signs of the language. A negative number starts with `-`, unless it rounds to zero. Each language groups the thousands in its own way: Spanish, Polish and Italian write `1234` whole and group from five digits up, and Hindi groups by the Indian system, such as `1,23,45,678`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `style` | string | `'decimal'` | The kind of number. The style `'decimal'` writes a plain number. The style `'percent'` writes a ratio as a percentage, so `0.25` is `25%`. The style `'currency'` writes an amount of the currency `currency`. The style `'compact'` writes a short form, such as `1.2K`, `2,5 Mio.` or `1.2万`. |
| `minimumFractionDigits` | integer | by style | The fewest digits after the decimal mark, from `0` to `20`. |
| `maximumFractionDigits` | integer | by style | The most digits after the decimal mark, from `0` to `20`. |
| `currency` | string | `'USD'` | The ISO code of the currency. The language places its symbol. |
| `grouping` | boolean | `true` | Whether to group the thousands. |
| `language` | string | the current language | The language whose marks to use. |

The fraction digits default by style:

- A decimal number shows from 0 to 3 digits.
- A percentage shows none.
- An amount shows the digits of its currency, such as none for `JPY` and 2 for `EUR`.
- A compact number shows one digit below ten and none from ten up, and a minimum alone adds digits only to a number that shows fewer.
- When you give only one of the two options, the other moves so that the minimum never passes the maximum.

A tie rounds away from zero on every platform, by the digits of the number as it is written: `2.5` without fraction digits is `3`, `-2.5` is `-3` and `1.005` with two digits is `1.01`.

The language also places the percent sign and the currency symbol, such as `25 %` and `1.234,50 €` in German or `%25` in Turkish. The symbol of a currency is the one that the language uses for it, and a code that the language has no symbol for prints itself, such as `XYZ 10.00`.

A compact number takes the largest scale of the language that it reaches, such as thousands or millions. A number below the first scale prints whole, such as `950`. A number that rounds up to the next scale moves to it, so `999950` prints `1M`.

A number that is not finite raises `A number to format must be finite.`. Another style raises `The style of a number must be "decimal", "percent", "currency" or "compact".`. Fraction digits out of range raise `Fraction digits run from 0 to 20, with the minimum not above the maximum.`. A currency that is not three capital letters raises `A currency is its ISO 4217 code of three capital letters, such as "EUR".`.

```lua
local localization = require('haylen.localization')

print(localization.formatNumber(1234567.5, {language = 'de'})) -- 1.234.567,5
print(localization.formatNumber(0.25, {style = 'percent', language = 'en'})) -- 25%
print(localization.formatNumber(9.99, {style = 'currency', currency = 'EUR', language = 'fr'})) -- 9,99 €
print(localization.formatNumber(1500000, {style = 'compact', language = 'en'})) -- 1.5M
```

#### localization.formatDate(seconds, options)

Writes a moment in Unix seconds, such as the value of `os.time()`, as a date, a time or both. A fraction of a second is dropped.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `date` | string or `false` | `'medium'` | The style of the date: `'short'`, `'medium'`, `'long'`, `'full'` with the day of the week, or `'month'`, the month with its year alone, such as `June 2026` or `2026年6月`. The value `false` leaves the date out. |
| `time` | boolean | `false` | Whether to add the time after the date, in the clock of the language. |
| `timeZoneOffset` | integer | the time zone of the device | A fixed offset from UTC in seconds, from `-64800` to `64800`, 18 hours, such as `3600` for one hour ahead. |
| `language` | string | the current language | The language whose patterns and names to use. |

The style `'short'` writes the date with numbers, and the longer styles write the names of the months and days of the language. The time follows the clock of the language, with 12 or 24 hours, such as `2:05 PM` in English and `14:05` in British English, and the language joins the date and the time.

Another date style raises `The date of a date format must be "short", "medium", "long", "full", "month" or false.`. A format with `date = false` and no `time` raises `A date format writes the date, the time or both. Give "date" a style or set "time" to true.`. An offset beyond 18 hours raises `A time zone offset runs from -64800 to 64800 seconds.`, and a moment that the offset moves past the range of 64-bit integers raises `The moment is too far from 1970 to shift by the time zone offset.`. A moment that is not finite or lies beyond the range of 64-bit integers raises `A moment to format is a finite number of seconds within the range of 64-bit integers.`. Without `timeZoneOffset`, a moment that the system cannot convert to the time zone of the device raises `The system cannot express the moment <seconds> in the time zone of the device.`.

```lua
local localization = require('haylen.localization')

print(localization.formatDate(1791900300, {date = 'long', time = true, timeZoneOffset = 0, language = 'en'})) -- October 13, 2026, 2:05 PM
print(localization.formatDate(os.time(), {date = 'short', language = 'en-GB'}))
print(localization.formatDate(os.time(), {date = false, time = true}))
```

#### localization.formatList(items, options)

Joins the list of strings `items` with the words and separators of the language. Two items join with the word, such as `red or blue`. Longer lists put separators between the items and the word before the last one. English writes a comma before the word, as in `apples, pears, and plums`, while British English writes `apples, pears and plums` and Japanese writes `apples、pears、plums`. One item comes back as it is, and an empty list gives an empty string.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'and'` | The word that joins the items: `'and'` or `'or'`. |
| `language` | string | the current language | The language whose words to use. |

Another type raises `The type of a list must be "and" or "or".`.

```lua
local localization = require('haylen.localization')

print(localization.formatList({'Ada', 'Grace', 'Hedy'}, {language = 'en'})) -- Ada, Grace, and Hedy
print(localization.formatList({'red', 'blue'}, {type = 'or', language = 'es'})) -- red o blue
```

### Calendars

The calendar of a language lays out date and time pickers, such as the [`datePicker` and `timePicker`](ui.md#uidatepickerproperties) of `haylen.ui`. The Gregorian calendar is the one calendar the engine supports, and each language brings the day that starts its weeks, the names of its days and months and its clock, which the system of the device knows. A language that the system lacks takes the calendar of its base language, or of English. A browser without the week of `Intl.Locale`, such as Firefox before 153, takes the first day of the week from the data of the CLDR, so the date pickers start their weeks on the same day in every browser.

#### localization.firstDay(options)

Returns the day that starts the weeks of a language as its name, `'sunday'` to `'saturday'`, such as `'sunday'` in English, `'monday'` in German and `'saturday'` in Arabic. The option `language` picks another language than the current one.

#### localization.dayNames(options)

Returns the seven names of the days of a language from Sunday. The option `width` is `'long'`, the default, for names such as `Monday`, or `'short'` for names such as `Mon`, and `language` picks another language than the current one.

#### localization.monthNames(options)

Returns the twelve names of the months of a language from January, with the options of `dayNames`.

#### localization.hourCycle(options)

Returns `'h12'` for a language whose clock counts twelve hours with a period before and after noon, such as English, or `'h23'` for a clock of twenty-four hours, such as French. The option `language` picks another language than the current one.

Another width raises an error that names the width, and an unknown option raises `Unknown option "<key>".`.

```lua
local localization = require('haylen.localization')

local first = localization.firstDay({language = 'de'}) -- monday
local days = localization.dayNames({width = 'short', language = 'en'}) -- Sun, Mon, ...
local months = localization.monthNames({language = 'pt'}) -- janeiro, fevereiro, ...
print(first, days[2], months[3], localization.hourCycle({language = 'en'})) -- monday Mon março h12
```

## Events

The module publishes this event on [`haylen.events`](events.md#devices-and-system). It comes at the start of the frame after the change, once, however many changes the frame made. Texts given as keys to GUIs change by themselves, so the event serves texts that the app keeps, such as those it drew into a texture.

| Event | When | Data |
| --- | --- | --- |
| `languageChanged` | The current language changed, because the app picked one, the languages of the system changed, the fallback changed or the app added a language that matches better. | `{language, previous}`, where `previous` is empty when no language was current before. |

```lua
local events = require('haylen.events')

events.on('languageChanged', function(change)
    print('The language went from ' .. change.previous .. ' to ' .. change.language .. '.')
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `A localization table needs a language.` | The function `localization.addTexts` received an empty language. |
| `The language tag "<tag>" is not valid. Write a language such as "en", with a script or a region where it needs one, such as "zh-Hans", "pt-BR" or "pt_BR".` | A function received a text that is no language tag. |
| `The localization file "<path>" is not named after a language tag. Name it after its language, such as "en.json", "pt-BR.json" or "pt_BR.json".` | The function `localization.loadFolder` found a file whose name is no language tag. |
| `A table that a value holds is a list with the keys 1 to its length or a map with string keys, not a mix of both.` | The function `localization.addTexts` received a list instead of a table with string keys, or a language table or the arguments hold a table with keys that are no strings. |
| `The key "<key>" of the table of "localization.addTexts" needs a text, a plural form or a group of entries, not <value>.` | A language table holds a number, a boolean or a list. A language file names itself in place of the table, as `of "locale/en.json"`. |
| `The key "<key>" of the table of "localization.addTexts" nests deeper than 32 levels.` | A language table nests its groups more than 32 levels deep. |
| `The key "@direction" of the table of "localization.addTexts" needs "leftToRight" or "rightToLeft", not <value>.` | A language table declares another direction. |
| `The file "<path>" is not valid JSON. Check line <line>, column <column>.` | The function `localization.loadFolder` found a broken file. |
| `No localization table was added for "<language>".` | The function `localization.setFallback` or `localization.direction` named a language that was never added. |
| `The arguments of a text are a table of their names, such as {name = 'Ana'}, or nothing.` | The function `localization.text` or `localization.format` received a list as arguments. |
| `A value holds nil, booleans, numbers, strings, vectors, rotations, colors and tables of them, not a <type>.` | A language table or the arguments hold a function, a thread or another userdata. |
| `A number to format must be finite.` | The function `localization.formatNumber` received NaN or an infinity. |
| `The style of a number must be "decimal", "percent", "currency" or "compact".` | The function `localization.formatNumber` received another style. |
| `Fraction digits run from 0 to 20, with the minimum not above the maximum.` | The fraction digits of `localization.formatNumber` are out of range. |
| `The date of a date format must be "short", "medium", "long", "full", "month" or false.` | The function `localization.formatDate` received another date style. |
| `A time zone offset runs from -64800 to 64800 seconds.` | The function `localization.formatDate` received an offset beyond 18 hours. |
| `The type of a list must be "and" or "or".` | The function `localization.formatList` received another type. |
| `The plural rules need the method "<method>", which returns the plural category of a count, such as "one" or "other".` | The function `localization.addPluralRules` received rules without `select` or `selectOrdinal`. |
| `The plural category needs a finite count, not <count>.` | The function `localization.pluralCategory` received NaN or an infinity. |
| `Unknown option "<key>".` | An options table holds a key that the function does not take. |
