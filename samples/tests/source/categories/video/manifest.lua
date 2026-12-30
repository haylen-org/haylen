-- The tests of the category in menu order.
return {
    prefix = 'VID',
    title = 'Video',
    description = 'Video files decoded by the decoder of each platform into a texture that sprites and the UI draw, with their sound through the mixer, and the frames of plugins on the GPU.',
    content = {'plugins/video.svg', 'text/fonts/lilita-one-regular.ttf'},
    tests = {
        {code = 'VID-001', dimension = '2d', title = 'Video playback', description = 'A clip that plays, pauses, seeks, loops and changes its speed and volume, drawn as sprites and as an image of the UI, with its sound on the music bus.', module = 'playback', platforms = {'macos', 'windows', 'linux', 'ios', 'tvos', 'android', 'web'}, unsupported = {headless = 'The headless platform decodes no video files.'}},
        {code = 'VID-002', dimension = '2d', title = 'Frames without a copy', description = 'The video of the native part of the demo plugin in buffers of the GPU, shown at full resolution with its frame time and how many frames came without a copy.', module = 'frames-without-copy', platforms = {'macos', 'windows', 'linux', 'ios', 'tvos', 'android', 'web'}, unsupported = {headless = 'The headless platform loads no native parts of plugins.'}},
    },
}
