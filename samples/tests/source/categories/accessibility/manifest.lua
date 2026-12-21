-- The tests of the category in menu order.
return {
    prefix = 'ACC',
    title = 'Accessibility',
    description = 'The accessibility settings of the system and what follows them, the elements that screen readers read with their actions and announcements, and the deficiencies of color vision.',
    tests = {
        {code = 'ACC-001', dimension = '2d', title = 'Accessibility settings', description = 'The text scale, reduced motion, high contrast, reduced transparency and screen reader of the system, live, with the UI that follows.', module = 'settings'},
        {code = 'ACC-002', dimension = '2d', title = 'Screen reader elements', description = 'The elements a screen reader reads of a form, with their roles, labels, values and states, the actions it performs and announcements.', module = 'screen-reader'},
        {code = 'ACC-003', dimension = '2d', title = 'Color vision', description = 'Colors that tell things apart, as protanopia, deuteranopia and tritanopia see them, and corrected for each.', module = 'color-vision'},
        {code = 'ACC-004', dimension = '2d', title = 'Live elements and text', description = 'A field whose characters, words and lines a screen reader moves through, selects and replaces, a status that tells its changes politely and an alert that tells them at once.', module = 'live-text'},
    },
}
