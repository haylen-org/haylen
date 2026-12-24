-- The tests of the category in menu order.
return {
    prefix = 'FIL',
    title = 'Files and storage',
    description = 'The files of the package, the user folder through "haylen.storage", save slots, the saves that two devices share, the state an app resumes and the folder of an app group.',
    tests = {
        {code = 'FIL-001', dimension = '2d', title = 'Package files', description = 'Text, JSON and binary files read from the content folder of the package, with charts of the app that load as JSON under an extension of their own.', module = 'package'},
        {code = 'FIL-002', dimension = '2d', title = 'User folder with storage', description = 'Write, read, append, list, "exists", sizes and remove, synchronously with "haylen.storage".', module = 'storage'},
        {code = 'FIL-004', dimension = '2d', title = 'Save slots', description = 'Saving, loading and deleting named slots with the summaries a load menu shows.', module = 'save-slots'},
        {code = 'FIL-007', dimension = '2d', title = 'Save versions', description = 'A slot of version 1 read by version 3 through migrations, the backup of every write, a damaged slot that its backup replaces and a slot moved to another device.', module = 'save-versions'},
        {code = 'FIL-008', dimension = '2d', title = 'Resume state', description = 'A screen and coins that a launch after the system ended the app in the background finds again, with how long ago the app left.', module = 'resume-state'},
        {code = 'FIL-009', dimension = '2d', title = 'App group', description = 'A note in the folder that the app shares with its extensions, written and read back, which the widget of "native-demo" shows on the Home Screen of an iPhone or an iPad.', module = 'app-group',
            platforms = {'windows', 'linux', 'ios', 'tvos', 'android', 'web', 'headless'},
            unsupported = {macos = 'macOS gives the desktop player no folder of a group and asks the person before an app without a signing profile of the group reaches it.'}},
        {code = 'FIL-010', dimension = '2d', title = 'Two devices', description = 'A phone and a tablet that both played while they were offline, over a save backend in the memory of "native-demo": what each one holds, the state that every push and pull answered, and the player who chooses which save stays or merges both.', module = 'two-devices'},
    },
}
