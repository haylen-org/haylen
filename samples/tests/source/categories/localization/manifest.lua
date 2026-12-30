-- The tests of the category in menu order.
return {
    prefix = 'LOC',
    title = 'Localization',
    description = 'Translated text in six languages with arguments, plurals, nested keys, a fallback language, the best match for the device, the languages of the system, fonts per language and right-to-left layouts.',
    content = {'camera-2d/clouds.png', 'camera-2d/ground.png', 'camera-2d/hills.png', 'camera-2d/mountains.png', 'text/fonts/mplus-1p-regular.ttf', 'text/fonts/noto-sans-arabic-regular.ttf', 'text/fonts/noto-sans-devanagari-regular.ttf', 'text/fonts/space-mono-regular.ttf'},
    tests = {
        {code = 'LOC-001', dimension = '2d', title = 'Switching languages', description = 'A title screen whose every text changes the moment the language does.', module = 'switch'},
        {code = 'LOC-002', dimension = '2d', title = 'Arguments', description = 'Names, numbers and booleans in placeholders, and escaped braces.', module = 'arguments'},
        {code = 'LOC-003', dimension = '2d', title = 'Plurals', description = 'Forms picked by count with the rules of each language, up to the "few" and "many" of Arabic.', module = 'plurals'},
        {code = 'LOC-004', dimension = '2d', title = 'Nested keys', description = 'Groups of keys in the language files, read with dotted keys.', module = 'nested'},
        {code = 'LOC-005', dimension = '2d', title = 'Fallback language', description = 'Keys a language lacks, taken from the fallback language, and keys no language has.', module = 'fallback'},
        {code = 'LOC-006', dimension = '2d', title = 'Best match', description = 'Tags in any form written the canonical way and matched to the languages of the app: the same tag, a shorter tag or another region.', module = 'best-match'},
        {code = 'LOC-007', dimension = '2d', title = 'Fonts per language', description = 'One font family whose fallbacks draw Japanese in every component.', module = 'fonts'},
        {code = 'LOC-008', dimension = '2d', title = 'Layout follows the text', description = 'Buttons and paragraphs that measure again for each language, a pseudo translation that finds overflows and a title that shrinks to fit.', module = 'relayout'},
        {code = 'LOC-009', dimension = '2d', title = 'Right-to-left interface', description = 'Arabic mirrors the whole interface, and nodes with a direction of their own keep it.', module = 'direction'},
        {code = 'LOC-010', dimension = '2d', title = 'Numbers, dates and lists', description = 'Decimals, percentages, amounts, compact numbers, dates in every style, lists and the plural and ordinal categories of ten languages.', module = 'formats'},
        {code = 'LOC-011', dimension = '2d', title = 'Languages of the system', description = 'The language that follows the device until the app picks one, and the events of every change of either.', module = 'system'},
    },
}
