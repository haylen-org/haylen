# 🌍 Localization

This guide explains how a Haylen app ships its texts in several languages. It covers the files of each language, the section of `haylen.json` that loads them, the form of language tags, how the engine picks the current language from the device or from the choice of the app, where each platform keeps the languages of the person, and how the app reacts when the language changes. The [`haylen.localization`](../lua-api/localization.md) reference lists every function, option and error.

## Texts per language

An app keeps its texts out of its code. Each language has one JSON file, and every file uses the same keys, such as `menu.play` or `hud.day`. The code asks for a key, and the engine answers with the text in the current language.

```text
content/
  locale/
    en.json
    pt-BR.json
    es.json
```

A file nests its keys in groups, and a key may hold a plural form or placeholders that the code fills. Here is `content/locale/en.json`:

```json
{
  "menu": {"play": "Play", "quit": "Quit"},
  "hud": {
    "day": "Day {day}",
    "wood": {"one": "{count} log", "other": "{count} logs"}
  }
}
```

And here is how the code shows those texts, in a GUI and on the screen:

```lua
local graphics2d = require('haylen.graphics2d')
local localization = require('haylen.localization')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Hud = {}

function Hud:enter()
    self.gui = ui.mount(ui.button{text = {key = 'menu.play'}}, {owner = self})
end

function Hud:render()
    graphics2d.beginScreen()
    graphics2d.drawText(nil, localization.text('hud.wood', {count = 3}), 20, 20)
end

scene.push(Hud)
```

A GUI resolves a text written as `{key = ...}` each time it draws, so it never needs to be built again for another language. Text drawn by the code itself is asked for again on the next frame, so it follows the language too.

## Configuring the languages

The section `localization` of `haylen.json` loads the folder of the languages before any Lua runs. So the first scene already shows the right language, and an autoload can read texts in its `start` hook.

```json
{
    "localization": {
        "folder": "locale",
        "fallback": "en"
    }
}
```

- The `folder` is relative to `content/`. Every `.json` file in it becomes the language that its name tells.
- The `fallback` gives every text that another language lacks. Without it, the first file in the folder, in the order of the names, is the fallback.
- The `language` picks the language of the app from the start, such as `"pt-BR"`. Most apps leave it out, so they follow the device.

The folder is content, so a protected release may not hold it on the device when the app starts, as on a web page, which downloads its content after the page opens. The engine never reads a language file that is not on the device. It holds the start of the app while the [content manager](../content/content.md#what-the-manager-does-on-its-own) brings the folder, behind the update screen, and loads each language once its file is there, still before any Lua runs. Files that ship with the app load at once, so the update screen already speaks the language of the app, as [Texts of the update screen](#texts-of-the-update-screen) describes. A rule of `content.delivery` may deliver the folder later, such as `{"match": "locale/**", "mode": "onDemand"}`, and the folder still comes down before the app starts.

The engine checks the section when the app starts, so a misspelled tag, a fallback without its file or an empty folder shows on the error screen with a sentence that says what to fix. The [`haylen.json` reference](../reference/haylen-json.md#localization) lists the fields and their messages. A folder that the app loads later joins the same catalog through `localization.loadFolder`. A folder that downloads when the app asks for it, such as the dialogue of an expansion that a rule delivers on demand, loads through `localization.loadFolderAsync`, which brings its files first, since a synchronous load never waits for a download.

## Language tags

A language tag names a language, and maybe its script and its region: `en`, `en-US`, `pt-BR`, `zh-Hans-CN`. Platforms, files and people write tags in many ways, such as `pt_BR`, `PT-br` or `pt-BR`. The engine takes all of them and keeps one canonical form, the one of BCP 47:

| Written | Canonical |
| --- | --- |
| `en`, `EN` | `en` |
| `en_us`, `EN-us` | `en-US` |
| `pt_BR`, `pt-br` | `pt-BR` |
| `zh_hans_cn` | `zh-Hans-CN` |
| `es-419` | `es-419` |
| `en-US-u-mu-celsius` | `en-US` |

The last row shows an extension, the units that the person prefers on Android. Extensions do not change the language, so the canonical form drops them. A text that is no tag at all, such as `English` or `pt BR`, is an error. Every function of `haylen.localization` and every list of `haylen.system` gives tags back in the canonical form, so the code compares them as plain strings.

## Choosing the language

The engine keeps one current language. It comes from one of two places.

- **The device.** Every app starts by following the languages that the person prefers on the device, in their order. The first of them that the app can serve wins. If the person changes the languages while the app runs, the current language follows.
- **The app.** A call of `localization.setLanguage` picks a language, such as the one the player chose in the settings. From then on, the device no longer decides. A call of `localization.followSystem` gives the decision back to the device.

In both cases the wanted tag may not be one of the files of the app, so the engine looks for the closest one. Say the app has `en`, `pt-BR`, `es-MX` and `zh-Hans`.

1. The same tag wins. A device in `es-MX` gets `es-MX`.
2. Then a shorter tag, made by dropping the last part, again and again. A device in `zh-Hans-SG` gets `zh-Hans`. A tag without a script whose region decides it takes that script first, so a device in `zh-TW`, `zh-HK` or `zh-MO` looks for `zh-Hant`, and one in `zh-CN` or `zh-SG` for `zh-Hans`.
3. Then another region of the same language, the one the app added first. A device in `pt-PT` gets `pt-BR`, and one in `es-ES` gets `es-MX`. Scripts must agree where both tags name one or have a region that decides it, so a device in `zh-Hant-TW` or `zh-HK` does not get `zh-Hans`, and an app that writes its languages as `zh-CN` and `zh-TW` gives `zh-TW` to a device in `zh-Hant-HK`.
4. Then the fallback language. A device in `de-DE` gets `en`.

While the app follows the device, the engine tries the steps for the first language of the person, then for the second, and so on, before it takes the fallback. So a person who prefers `de-DE` and then `es-ES` gets `es-MX`, not English.

The choice of the app stays when languages are added later. So an app can pick the stored choice of the player first and load an extra folder after, and the current language moves to the better match as soon as it is there.

```lua
local localization = require('haylen.localization')
local preferences = require('haylen.preferences')

-- The player picked a language in a previous session, or the device decides.
local chosen = preferences.get('settings.language')
if chosen then
    localization.setLanguage(chosen)
else
    localization.followSystem()
end
```

## Where the languages come from

Each platform keeps the languages of the person in its own place. The engine reads them through the API of each platform, and [`system.languages()`](../lua-api/system.md#systemlanguages) gives the list to the app.

| Platform | Where the engine reads them | How a change reaches a running app |
| --- | --- | --- |
| macOS and Mac Catalyst | `NSLocale.preferredLanguages`, which holds the language order of the settings, the language that the settings give the app alone and the launch argument `-AppleLanguages`. | The engine reads the list again whenever the system posts `NSCurrentLocaleDidChangeNotification`. |
| iOS, iPadOS, tvOS and visionOS | `NSLocale.preferredLanguages`, as on macOS. | The system ends the app when the person changes the language of the device or of the app, so the app starts again with the new list. A change of the region posts `NSCurrentLocaleDidChangeNotification`, which the engine follows. |
| Android | The locales of the configuration of the application, which are the languages of the system or, from Android 13, the language that the settings give the app alone, also while no activity runs. | The configuration of the application reports the new list, and the activity handles the change itself, because the manifest of the template lists `locale` in its `configChanges`. |
| Web | `navigator.languages`, the languages of the settings of the browser. | The event `languagechange` of the page. |
| Windows | `GetUserPreferredUILanguages`, the display languages of the user. | The message `WM_SETTINGCHANGE` with `intl`, which Windows sends when the language settings change. |
| Linux | The variables of the environment, the way gettext reads them: the list of `LANGUAGE`, then the first of `LC_ALL`, `LC_MESSAGES` and `LANG` that is set. A locale of `C` or `POSIX` names no language, and then `LANGUAGE` is not read. | It never does. The session sets the environment of a process when the process starts, so a new language reaches the app at its next start. |

The settings of iOS and of Android 13 and later show a language row for an app that lists its languages in its package. The tooling lists the languages of `localization.folder` there: in `CFBundleLocalizations` and `CFBundleDevelopmentRegion` of the `Info.plist` on Apple platforms, in the locale config that `android:localeConfig` of the manifest names on Android, and in the resources of the MSIX package on Windows. So a person picks a language for the app alone with nothing for you to add, and the stores show the languages that the app speaks.

To try another language without changing the device, start the app with the language of the platform:

| Platform | How |
| --- | --- |
| macOS | Start the player with `-AppleLanguages '(pt-BR)'` after its arguments. |
| iOS simulator | Run `xcrun simctl launch <device> <identifier> -AppleLanguages '(pt-BR)'`. |
| Android emulator | Run `adb shell cmd locale set-app-locales <package> --locales pt-BR` on Android 13 and later, and `--locales ''` to undo it. |
| Web | Start the browser with `--lang=pt-BR`, as Chrome takes it. |
| Linux | Start the app with `LANG=pt_BR.UTF-8`. |

## Reacting to a change

A GUI shows a new language on its next frame by itself. Code that keeps a text, such as one drawn into a texture or a list of names that it built once, listens to the event `languageChanged`. It arrives at the start of the frame after the change, whatever caused it: the app, the device or a language added later. The event `systemLanguagesChanged` of `haylen.system` tells of a change of the list of the device, even when the app chose its own language and the current language stays.

```lua
local events = require('haylen.events')
local localization = require('haylen.localization')

local title = localization.text('menu.title')
events.on('languageChanged', function(change)
    title = localization.text('menu.title')
    print('The texts are now in ' .. change.language .. '.')
end)
```

A settings screen usually offers the languages of the app and one more entry that follows the device. The entry calls `localization.followSystem`, and the others call `localization.setLanguage` and keep the choice in [`haylen.preferences`](../lua-api/preferences.md).

## Texts from plugins

A plugin can bring texts that are not in the package, such as a service that updates the texts of the app from a server without a new release. It adds a source of texts to `haylen.localization.CatalogSources` of the [plugin contract](../reference/contract.md), under an owner whose end removes the source with its texts. The engine asks each source once for every language that becomes the current or the fallback language, and the source answers with `deliver` whenever it has the texts, at once or after a download, and again whenever they change on the server.

The texts of a source are the JSON text of a language file, read the way a file of the package is read, so a mistake fails the call with the same sentence. They lie over the texts of the package key by key, and a source added later lies over one added before it. The texts of the current or the fallback language show in the next frame, also in an app that redraws on change, while the texts of another language wait until that language shows.

```cpp
// A source that downloads the texts of each language, which the plugin adds once it starts.
class ServerTexts final : public haylen::localization::CatalogSourceProvider {
  public:
    void load(std::string_view language) override {
        download(std::string(language));
    }

    // Called on the frame thread once the download of a language finished.
    void downloaded(const std::string& language, const std::string& json) {
        sources.deliver(handle, language, json);
    }

    haylen::localization::CatalogSourcesClient sources;
    HaylenHandle handle = 0;

  private:
    // Starts the download of the texts of a language from the server of the app.
    void download(std::string language);
};

server.sources = haylen::localization::CatalogSourcesClient(sourcesObject);
server.handle = server.sources.add("remote-texts.Server", server.getClient(), owner);
```

Plugins of every language read the catalog through `haylen.localization.Catalogs`, which adds languages, returns the current and the fallback language and the added languages, picks a language, tells the direction of a language, fills a text with its arguments, finds the file of an asset in the current language with `getAssetPath`, counts its revision, which grows whenever a text may change, and publishes `LanguageChanged` with every change of the current language. The interface of the app, `haylen.localization` and the conversations read every text through the same service, so a plugin that provides `haylen.localization.Catalogs` in place of the catalog of the engine changes every text the app shows. The interface keeps each text it translated until the revision grows, so a frame that draws the texts of the frame before asks the catalog nothing.

## Plurals and placeholders

A placeholder such as `{name}` takes the value of the argument of that name. A key whose value lists plural categories, such as `one` and `other`, picks its form from the argument `count`, by the rules of the language that holds the text. Russian, Arabic and Polish have more forms than English, and the engine holds the rules of every language of the CLDR, the data of Unicode about languages. The [text section](../lua-api/localization.md#localizationtextkey-arguments) of the reference shows every case.

A language that the rules of the engine do not know, such as a language that a game invents for its world, gets rules of its own. The app adds them with `localization.addPluralRules`, and a plugin of any language adds them to `haylen.localization.PluralRules` of the [plugin contract](../reference/contract.md), each under an owner whose end removes them. Rules of a language also serve the languages under it without rules of their own, so rules of `pt` serve `pt-BR`, and rules added later answer first. The texts, `localization.pluralCategory` and the `selectPlural` and `selectOrdinal` of `haylen.localization.Catalogs` all pick their forms through them.

```cpp
// The rules of a language whose words for three, six and nine things take their own form, added by a plugin of C++.
haylen::localization::Catalog& catalog = engine.getService<haylen::localization::Catalog>();
const haylen::localization::Catalog::PluralRule rule{
    .select = [](double count) { return std::fmod(count, 3.0) == 0.0 ? haylen::localization::PluralRuleClient::Category::Few : haylen::localization::PluralRuleClient::Category::Other; },
    .selectOrdinal = {},
};
const haylen::core::Connection connection = catalog.addPluralRules("tlh", rule, getLifetime());
```

## Numbers, dates and lists

The functions `formatNumber`, `formatDate` and `formatList` write values with the marks and the words of the current language, such as `1.234,5` in German and `1,234.5` in English. They also take a `language` option for a value in another language. The text comes from the formatter of the platform, so every language that the system knows writes its numbers, dates and lists as the other apps of the system do. The [reference](../lua-api/localization.md#plurals-numbers-dates-and-lists) lists their options.

```lua
local localization = require('haylen.localization')

print(localization.formatNumber(1530000, {style = 'compact'}))
print(localization.formatDate(os.time(), {date = 'long', time = true}))
print(localization.formatList({'red', 'green', 'blue'}, {type = 'or'}))
```

## The formatter of each platform

The service `haylen.localization.Formatter` of the plugin contract writes the numbers, dates and lists and tells the calendar of a language, and the runtime of each platform provides it from its system. The plural rules stay in the engine, so a text takes the same form on every platform. They are the rules of every language of the CLDR, for counts and for ranks, and plugins add the rules of other languages through `haylen.localization.PluralRules`.

| Platform | Formatter |
| --- | --- |
| Apple platforms | The formatters of Foundation. Foundation offers no compact numbers and no lists joined with "or" to Objective-C, so the data of the CLDR writes those. |
| Android | The ICU of Android. The data of the CLDR writes the compact numbers, whose rounding the ICU lets nobody choose. It also writes what an older Android lacks: lists joined with "or" before Android 13, and the numbers of a language that keeps `1234` whole, such as Spanish, before Android 12. |
| Web | The `Intl` of the browser. The data of the CLDR gives the first day of the week where the browser lacks the week of `Intl.Locale`, such as Firefox before 153, and the names of the months, the days and the halves of a day, which `Intl` writes only inside a date. A language that the data lacks, such as Breton, takes its names from the browser. |
| Windows | The ICU of Windows in `icu.dll`, which Windows 10 1903 and later hold. The data of the CLDR writes the compact numbers, whose rounding the ICU lets nobody choose, and the lists joined with "or" on a Windows whose ICU lacks them. |
| Linux | The data of the CLDR, since the system has no formatter of its own. |
| Headless | The data of the CLDR, so the tests write the same text on every machine. |

The data of the CLDR is the file `engine/data/cldr-locales.json`, which the command `uv run python -m haylen_art.cldr_tables` writes from a release of the CLDR and `--check` writes again and compares. The library `haylen-cldr` carries it on every platform. The same command writes the plural rules into `engine/data/plural-rules.json`, where the languages that share their rules share one entry, and the engine itself carries that file.

A plugin of the engine that provides `haylen.localization.Formatter` replaces the formatter of the platform for its engine, for the Lua functions, the date pickers and the time pickers alike, such as a plugin that brings a formatter of its own data:

```cpp
// The member "formatter" is a class of the plugin that derives "haylen::localization::FormatterProvider" with its seven functions, such as "formatNumber" and "getCalendar".
void MyPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("my-formatter");
    definition.provide(haylen::localization::FormatterClient::kName, formatter.getObject());
}
```

## Calendars

Each language also brings its calendar: the day that starts its weeks, the names of its days and months and whether its clock counts twelve or twenty-four hours. A date picker follows the calendar of its language, so a German week starts on Monday and an Arabic one on Saturday. The Gregorian calendar is the one calendar the engine supports. The [reference](../lua-api/localization.md#calendars) lists the functions that read it.

```lua
local localization = require('haylen.localization')

print(localization.firstDay(), localization.hourCycle())
```

## Assets per language

Voiced lines and pictures with words can come in each language too. The function `localization.assetPath` looks for the asset under `i18n/<language>/` of the current language, then under its shorter tags, and gives the common path when no language has its own copy.

```lua
local assets = require('haylen.assets')
local localization = require('haylen.localization')

local intro = assets.load(localization.assetPath('voice/intro.ogg'))
```

## Texts of the interface

The interface writes a few texts by itself, such as the commands of the edit menu and the names that screen readers read for buttons without a text. Each one has a key of the catalog. It shows in English until the texts of the app hold the key, so an app in another language adds these keys to its language files. A missing key is no mistake and writes nothing to the log.

| Key | English text | Where it appears |
| --- | --- | --- |
| `haylen.ui.brightness` | `Brightness` | Screen readers read it for the brightness of the picker of a `colorField`. |
| `haylen.ui.close` | `Close` | Screen readers read it for the close button of a message or of a `window`. |
| `haylen.ui.color` | `Color` | Screen readers read it for the field of text in the picker of a `colorField`. |
| `haylen.ui.commandPlaceholder` | `Type a command` | The empty field of a `commandPalette` shows it. |
| `haylen.ui.copy` | `Copy` | The edit menu of a text field shows it where the system has no edit menu. |
| `haylen.ui.cut` | `Cut` | The edit menu of a text field shows it where the system has no edit menu. |
| `haylen.ui.degrees` | `{count} degrees` | Screen readers read it for the value of the hue in the picker of a `colorField`. It may be a plural form. |
| `haylen.ui.hue` | `Hue` | Screen readers read it for the hue of the picker of a `colorField`. |
| `haylen.ui.itemsShown` | `{first} to {last} of {count}` | Screen readers of iPhones, iPads, the Apple TV and the Vision Pro read it once a list scrolled by a page, with the first and the last item that show. |
| `haylen.ui.listEnd` | `End of the list` | Screen readers read it for the free room of a `list` under its last row while they carry an item that the list takes. |
| `haylen.ui.longPress` | `Long press` | Screen readers of iPhones, iPads, the Apple TV and the Vision Pro offer it as the name of the long press of an element. |
| `haylen.ui.nextMonth` | `Next month` | Screen readers read it for a button of the calendar of a `datePicker`. |
| `haylen.ui.nextYears` | `Next years` | Screen readers read it for a button of the years of a `datePicker`. |
| `haylen.ui.noPreview` | `This file has no preview.` | A `filePreview` shows it under the name of a file whose type has no view. |
| `haylen.ui.opacity` | `Opacity` | Screen readers read it for the opacity of the picker of a `colorField`. |
| `haylen.ui.outputMirror` | `On the external display` | Screen readers read it on iPhones and iPads for the elements of another display. |
| `haylen.ui.page` | `Page` | Screen readers read it for the control that turns the pages of a `carousel`. |
| `haylen.ui.pagePosition` | `{page} of {count}` | Screen readers read it for the page of a `carousel` that shows. |
| `haylen.ui.paste` | `Paste` | The edit menu of a text field shows it where the system has no edit menu. |
| `haylen.ui.previousMonth` | `Previous month` | Screen readers read it for a button of the calendar of a `datePicker`. |
| `haylen.ui.previousYears` | `Previous years` | Screen readers read it for a button of the years of a `datePicker`. |
| `haylen.ui.remove` | `Remove` | Screen readers read it for the cross of a `chip`. |
| `haylen.ui.saturation` | `Saturation` | Screen readers read it for the saturation of the picker of a `colorField`. |
| `haylen.ui.selectAll` | `Select All` | The edit menu of a text field shows it where the system has no edit menu. |
| `haylen.ui.sheetGrabber` | `Sheet grabber` | Screen readers read it for the grabber of a sheet. |

```json
{
    "haylen": {
        "ui": {
            "cut": "Recortar",
            "copy": "Copiar",
            "paste": "Colar",
            "selectAll": "Selecionar tudo",
            "degrees": {"one": "{count} grau", "other": "{count} graus"}
        }
    }
}
```

### Names of controls

A [`keyCapture`](../lua-api/ui.md#uikeycaptureproperties) names the key or the button that the person picked, such as `Left shift`. The key of each name is `haylen.ui.controls.` with the binding, whose colon becomes a dot, such as `haylen.ui.controls.key.leftShift`, `haylen.ui.controls.mouse.right` and `haylen.ui.controls.button.dpadUp`. The binding of an axis goes without its sign, such as `haylen.ui.controls.axis.leftX`, and the field writes the sign after the name. A face button of a gamepad goes by what the gamepad prints on it, such as `haylen.ui.controls.button.a` and `haylen.ui.controls.button.cross`, and by its place, such as `haylen.ui.controls.button.south`, while its labels are unknown. A control without a key keeps its English name, so an app translates only the controls that its players use.

In C++, `haylen::ui::EngineTexts` of `haylen/ui/EngineTexts.hpp` lists these texts, and a component of a plugin that needs one, such as a close button, takes it with `getText(haylen::ui::EngineTexts::Id::Close)` of its `ui::Context`.

### Texts of the update screen

The [update screen](../content/content.md#the-update-screen), which shows while an app downloads the content it needs to start, takes its texts from the catalog in the same way. No Lua ran yet, so only the files of the `localization` section can translate it. Keep them in the package of the app, since a language that still downloads leaves the screen in English until it arrives.

| Key | English text | Where it appears |
| --- | --- | --- |
| `haylen.content.browserFull` | `The browser keeps no more content for this site. Free some of its storage and try again.` | A browser refused more storage. |
| `haylen.content.bytes` | `{count} bytes` | A size under a kilobyte. It may be a plural form. |
| `haylen.content.checking` | `Checking the content on the device.` | The screen waits for the size of the download. |
| `haylen.content.deviceFull` | `The device ran out of room while the content downloaded. Free some room and try again.` | The disk filled during the download. |
| `haylen.content.downloadFailed` | `The content of the app could not be downloaded. Try again later.` | Every other failure, whose reason the log names. |
| `haylen.content.downloading` | `Downloading the content of the app, {received} of {total}.` | The bar fills. Both placeholders are sizes, such as `12.4 MB`. |
| `haylen.content.gigabytes` | `{size} GB` | A size in gigabytes, whose number has the decimal mark of the language. |
| `haylen.content.kilobytes` | `{size} KB` | A size in kilobytes. |
| `haylen.content.megabytes` | `{size} MB` | A size in megabytes. |
| `haylen.content.missing` | `The content that the app needs is not on the device. Install the app again.` | The app lacks content and names no server that has it. |
| `haylen.content.offline` | `The device is offline or the server cannot be reached. Connect to the internet and try again.` | The network failed. |
| `haylen.content.quit` | `Quit` | The button that closes the app, where the platform allows it. |
| `haylen.content.roomNeeded` | `The device needs {size} of free room for the content. Free some room and try again.` | The device lacks room before the download starts. |
| `haylen.content.terabytes` | `{size} TB` | A size in terabytes. |
| `haylen.content.tryAgain` | `Try again` | The button that starts the download again. |

The debug windows, the inspector and the error screen speak to the developer and stay in English.

## Testing the translations

The function `localization.setPseudo(true)` turns every text of the catalog into an accented, longer text between guillemets. Labels that cut their text, buttons that outgrow their space and fonts that lack a letter show at once, before the first translation exists. A text without the guillemets never went through the catalog, such as a [text of the interface](#texts-of-the-interface) whose key the app lacks. The tests of the category `LOC` of the test project show every part of this guide working on each platform.

## From C++

The class `haylen::localization::Catalog` of `haylen/localization/Catalog.hpp` holds the catalog, and `engine.getService<haylen::localization::Catalog>()` returns the one of the running app. Its methods carry the names of the Lua functions: `add`, `setLanguage`, `followSystem`, `isFollowingSystem`, `getLanguage`, `setFallback`, `getFallback`, `getLanguages`, `findBestMatch`, the static `normalizeTag`, `getDirection`, `has`, `getText`, the static `format`, `setPseudo`, `getRevision`, `addPluralRules`, which takes a `Catalog::PluralRule` with the functions `select` and `selectOrdinal` and returns a `core::Connection`, an empty `selectOrdinal` ranking every count as `other`, `selectPlural` and `selectOrdinal`. The arguments of `getText` and `format` are a `haylen::core::Variant` map of their names, or a null variant for none, where a text shows as it is, a whole number without a fraction and any other value as JSON writes it. The method `setSystemLanguages` hands it the languages of the system, which the plugin does at every change. The plugin `haylen::localization::LocalizationPlugin` of `haylen/localization/LocalizationPlugin.hpp` offers `loadFolder`, `loadFolderAsync`, which answers on the frame thread with the languages or the `assets::LoadError` of the first file that failed, and `getAssetPath`, and the assets of the type `catalog` hand out a `std::shared_ptr<haylen::localization::LanguageFile>` of `haylen/localization/LanguageFile.hpp` with the `language` and the `texts` of the file. Plugins of every language reach the catalog through `haylen.localization.Catalogs`, add sources of texts through `haylen.localization.CatalogSources` and add plural rules through `haylen.localization.PluralRules`, as [texts from plugins](#texts-from-plugins) describes. The client `haylen::localization::FormatterClient` of `haylen/localization/FormatterClient.hpp`, which `engine.findClient<haylen::localization::FormatterClient>()` returns, writes numbers, dates and lists and tells the calendar of a language, and fails with `core::ContractError` with the messages of Lua. The class `haylen::localization::Calendar` of `haylen/localization/Calendar.hpp` holds the arithmetic of the Gregorian calendar that the pickers lay out by: `getDaysInMonth`, `getWeekday`, `isLeapYear`, and `toFields` and `toLocalFields`, which split a moment into its fields at an offset or in the zone of the device.
