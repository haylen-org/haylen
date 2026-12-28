-- The tests of the category in menu order.
return {
    prefix = 'AUD',
    title = 'Audio',
    description = 'Music, effects, buses, filters, positional sound, interruptions and many voices with sounds synthesized for these tests.',
    tests = {
        {code = 'AUD-001', dimension = '2d', title = 'Music', description = 'Two streamed tracks with crossfades of any length, looping or played once, started partway, repeated from a loop start after an intro, paused, resumed and moved through with the cursor of their voice.', module = 'music'},
        {code = 'AUD-002', dimension = '2d', title = 'One-shot effects', description = 'Volume, pitch, pitch variation, pan, fades and the limit of voices of each sound.', module = 'one-shots'},
        {code = 'AUD-003', dimension = '2d', title = 'Buses', description = 'The bus tree with volumes, mutes and process modes, and what the game pause stops.', module = 'buses'},
        {code = 'AUD-004', dimension = '2d', title = 'Effects', description = 'Every filter, the delay and the reverb on a bus or on a voice, with tweened parameters.', module = 'effects'},
        {code = 'AUD-005', dimension = '2d', title = 'Positional audio', description = 'Sounds in the world around a listener that follows the camera, with fade models, panning and Doppler.', module = 'positional'},
        {code = 'AUD-006', dimension = '2d', title = 'Interruptions and lifecycle', description = 'Audio interruptions, route changes and app states as they happen, what the background does to the sound, a button that asks for the sound of an interruption, and a request of the audio session that lowers the music for a voice.', module = 'lifecycle'},
        {code = 'AUD-008', dimension = '2d', title = 'Voice limits', description = 'A hundred coins with and without the limit of their sound, a line whose priority outlasts bursts that fill every voice, and a tone that stops and resumes quickly without clicks.', module = 'voice-limits'},
        {code = 'AUD-009', dimension = '2d', title = 'Loudness and output', description = 'Thirty explosions with the limiter of the master bus on and off, its threshold and the gain it takes away, and the state and latency of the output with the unlock of a browser.', module = 'output'},
        {code = 'AUD-011', dimension = '2d', title = 'Seeking a long track', description = 'A streamed track of two and a half minutes, in Ogg Vorbis or in Ogg Opus, that jumps to its end, back to its start, ten seconds either way and anywhere at once, with the time each jump took until the sound played on.', module = 'seeking'},
        {code = 'AUD-013', dimension = '2d', title = 'Spectrum and waveform', description = 'The spectrum of the music or of the whole output as bars on a scale of octaves and its newest samples as a waveform, from an analyzer effect with its size and smoothing.', module = 'analyzer'},
        {code = 'AUD-014', dimension = '2d', title = 'Sound around the head', description = 'A crackling fire that circles the head of the listener, rises above and below it or passes close to the ears, through the responses of the ears or panned to the speakers, with the direction and the distance it plays from.', module = 'binaural'},
        {code = 'AUD-015', dimension = '2d', title = 'Synthesizer', description = 'A synthesizer that a script runs while it plays: plucked notes of a chosen wave from the keys or a melody, written into an audio stream once a frame and played through a low-pass filter, with the newest samples of the stream as a waveform and what every push took.', module = 'synthesizer'},
        {code = 'AUD-016', dimension = '2d', title = 'Effect chains', description = 'A melody through a chain of effects that a table of descriptions makes, a radio, a monster, a jet or an old console from compressors, distortion, pitch shift, flanger, chorus, gain and bitcrusher, with a sweep that tweens the named effect of each chain.', module = 'effect-chains'},
    },
}
