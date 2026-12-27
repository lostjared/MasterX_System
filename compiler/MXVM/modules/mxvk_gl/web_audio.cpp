#include "mxvk.h"

#include <emscripten.h>

namespace mxvk_gl {

// AudioBufferSourceNodes run on the browser audio thread. Rendering and
// asset uploads can stall the main thread without starving a mixer callback.
EM_JS(int, mxvk_web_open_audio, (), {
    const Context = globalThis.AudioContext || globalThis.webkitAudioContext;
    if (!Context) return 0;
    let context;
    try {
        context = new Context({latencyHint: "playback"});
        const compressor = context.createDynamicsCompressor();
        compressor.threshold.value = -6;
        compressor.knee.value = 6;
        compressor.ratio.value = 12;
        compressor.connect(context.destination);
        const unlockEvents = ["pointerup", "touchend", "keydown"];
        const resume = () => {
            if (context.state !== "running") context.resume().catch(() => {});
        };
        const fadeOut = (voice) => {
            const now = context.currentTime;
            voice.gain.gain.setValueAtTime(voice.gain.gain.value, now);
            voice.gain.gain.linearRampToValueAtTime(0, now + 0.008);
            voice.source.stop(now + 0.008);
        };
        Module.mxvkAudio = {
            context, compressor, unlockEvents, resume, fadeOut,
            sounds: new Map(), effects: new Set(), music: null, nextId: 1
        };
        // Trusted gestures unlock audio on browsers with autoplay restrictions.
        for (const event of unlockEvents) window.addEventListener(event, resume, true);
        return 1;
    } catch (error) {
        if (context) context.close().catch(() => {});
        console.warn("MXVK audio unavailable:", error);
        return 0;
    }
});

EM_JS(void, mxvk_web_close_audio, (), {
    const audio = Module.mxvkAudio;
    for (const event of audio.unlockEvents) window.removeEventListener(event, audio.resume, true);
    audio.context.close().catch(() => {});
    delete Module.mxvkAudio;
});

int open_audio() {
    return mxvk_web_open_audio();
}

void close_audio() {
    mxvk_web_close_audio();
}

} // namespace mxvk_gl

EM_JS(int, mxvk_web_has_audio, (), {
    return Module.mxvkAudio ? 1 : 0;
});

EM_ASYNC_JS(int, mxvk_web_load_audio, (const char *path, int music), {
    const audio = Module.mxvkAudio;
    if (!audio || !path) return -1;
    const name = UTF8ToString(path);
    try {
        const bytes = FS.readFile(name);
        const buffer = await audio.context.decodeAudioData(bytes.buffer);
        // Smooth the sample boundaries, including every seam of a loop.
        const fade = Math.min(Math.round(buffer.sampleRate * 0.004), Math.floor(buffer.length / 2));
        for (let channel = 0; channel < buffer.numberOfChannels; ++channel) {
            const samples = buffer.getChannelData(channel);
            for (let i = 0; i < fade; ++i) {
                const gain = i / fade;
                samples[i] *= gain;
                samples[samples.length - 1 - i] *= gain;
            }
        }
        const id = audio.nextId++;
        audio.sounds.set(id, {buffer, music: !!music});
        return id;
    } catch (error) {
        console.warn("MXVK could not load audio " + name + ":", error);
        return -1;
    }
});

EM_JS(int, mxvk_web_play_audio, (int id, int music, int loops), {
    const audio = Module.mxvkAudio;
    const sound = audio?.sounds.get(id);
    if (!sound || sound.music !== !!music || (music === 0 && audio.effects.size >= 8)) return 0;
    const context = audio.context;
    const source = context.createBufferSource();
    const gain = context.createGain();
    const voice = {id, source, gain};
    const now = context.currentTime;

    if (music && audio.music) audio.fadeOut(audio.music);
    source.buffer = sound.buffer;
    source.loop = loops !== 0;
    gain.gain.value = music ? 0.65 : 0.4;
    source.connect(gain);
    gain.connect(audio.compressor);
    if (music) audio.music = voice;
    else audio.effects.add(voice);
    source.onended = () => {
        if (audio.music === voice) audio.music = null;
        audio.effects.delete(voice);
        source.disconnect();
        gain.disconnect();
    };
    source.start(now);
    if (loops > 0) source.stop(now + sound.buffer.duration * (loops + 1));
    return 1;
});

EM_JS(int, mxvk_web_audio_playing, (int id, int music), {
    const audio = Module.mxvkAudio;
    if (!audio) return 0;
    if (music) return audio.music?.id === id ? 1 : 0;
    for (const effect of audio.effects) if (effect.id === id) return 1;
    return 0;
});

EM_JS(int, mxvk_web_stop_music, (), {
    const audio = Module.mxvkAudio;
    if (!audio) return 0;
    if (audio.music) {
        audio.fadeOut(audio.music);
        audio.music = null;
    }
    return 1;
});

int mxvk_has_audio(void) {
    return mxvk_web_has_audio();
}

int mxvk_audio_load(const char *path, int music) {
    return mxvk_web_load_audio(path, music);
}

int mxvk_audio_play(int id, int music, int loops) {
    return mxvk_web_play_audio(id, music, loops);
}

int mxvk_audio_playing(int id, int music) {
    return mxvk_web_audio_playing(id, music);
}

int mxvk_audio_stop_music(void) {
    return mxvk_web_stop_music();
}
