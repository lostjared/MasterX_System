/*
Adapted for MasterX from MXVK shaders/F/fractal-gen.glsl.

MIT License

Copyright (c) 2026 Jared Bruni

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

varying vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

// accumulated time value, affected by speed and audio when enabled
// input video frame texture
// viewport resolution in pixels (width, height)
// mouse position: xy = current, zw = click start (drag)
// audio amplitude scaled by sensitivity
// raw audio amplitude before sensitivity scaling
// elapsed wall-clock time in seconds
// current frame number
// time since last frame in seconds
// current date/time: (year, month, day, seconds since midnight)
// position of last mouse click
// target frame rate
uniform vec3 iChannelResolution[4]; // resolution of each texture channel
uniform float iChannelTime[4]; // playback time for each texture channel
// audio sample rate in Hz (e.g. 44100)
// peak absolute sample value in current audio buffer
// RMS energy of current audio buffer
// exponentially smoothed amplitude for gradual transitions
// bass energy (below ~300 Hz)
// mid-range energy (~300-3000 Hz)
// treble energy (above ~3000 Hz)
// estimated dominant frequency in Hz via zero-crossing rate

void main(void) {
			 vec2 uv = vec2(vUV.x, 1.0 - vUV.y);
    float aspect = uResolution.x / uResolution.y;

    // Center and aspect-correct coordinates for fractal space
    vec2 p = (uv - 0.5) * vec2(aspect, 1.0);
    // Audio values are already boosted by acmx2 (sense * 40)
    // Clamp them to sane ranges to prevent fractal divergence
    float lo  = clamp(0.0,    0.0, 1.5);
    float mid = clamp(0.0,    0.0, 1.5);
    float hi  = clamp(0.0,   0.0, 1.5);
    float pk  = clamp(0.0,   0.0, 1.5);
    float rms = clamp(0.0,    0.0, 1.5);
    float sm  = clamp(0.0, 0.0, 1.5);

    // =========================================================
    // FRACTAL FOLD — each amp_ uniform drives a different fold
    // =========================================================
    float t = uTime * 0.3;
    const int ITERS = 6;

    for (int i = 0; i < ITERS; i++) {
        // abs fold (box fold) — bass drives fold offset
        p = abs(p) - (0.5 + lo * 0.15);

        // Rotation fold — mids drive rotation angle
        float angle = t + mid * 0.5 + float(i) * 0.5;
        float ca = cos(angle), sa = sin(angle);
        p = mat2(ca, -sa, sa, ca) * p;

        // Inversion fold (circle inversion) — peak drives radius
        float r2 = dot(p, p) + 0.001;
        float invRadius = 0.2 + pk * 0.15;
        if (r2 < invRadius) {
            p /= r2;
        }

        // Scale fold — RMS drives the scaling factor
        float s = 1.2 + rms * 0.15;
        p = p * s - vec2(0.6 + sm * 0.15);

        // Conditional fold — treble flips axes
        if (hi > 0.4) {
            p = vec2(p.y, -p.x) * (1.0 + hi * 0.1);
        }

        // Clamp to prevent divergence
        p = clamp(p, -3.0, 3.0);
    }

    // Map fractal position back to texture UV
    float warpStrength = 0.05 + sm * 0.05;
    vec2 fracUV = uv + p * warpStrength * 0.015;

    // Mirror-tile the UVs so we never go out of bounds
    fracUV = abs(fract(fracUV * 0.5) * 2.0 - 1.0);

    // Chromatic split driven by treble (color separation)
    float chromaShift = 0.002 + hi * 0.008;
    vec2 dir = normalize(p + 1e-6);
    float r = texture2D(uTex, clamp(fracUV - dir * chromaShift, 0.0, 1.0)).r;
    float g = texture2D(uTex, clamp(fracUV, 0.0, 1.0)).g;
    float b = texture2D(uTex, clamp(fracUV + dir * chromaShift, 0.0, 1.0)).b;
    vec3 tex = vec3(r, g, b);

    // Fractal coloring from orbit trap distance
    float trap = length(p);
    vec3 fracColor;
    fracColor.r = 0.5 + 0.5 * sin(trap * 0.3 + t + lo * 1.0);
    fracColor.g = 0.5 + 0.5 * sin(trap * 0.3 + t * 1.3 + mid * 1.0);
    fracColor.b = 0.5 + 0.5 * sin(trap * 0.3 + t * 1.7 + hi * 1.0);

    // Mix fractal color with texture — RMS controls blend
    float blend = 0.15 + rms * 0.1;
    vec3 finalColor = mix(tex, tex * fracColor * 1.5, blend);

    // Brightness pulse from peak — visible flash on transients
    finalColor *= 1.0 + pk * 0.6;

    // Edge glow from smooth — persistent energy adds glow
    float edge = exp(-0.3 * trap);
    finalColor += fracColor * edge * sm * 0.3;

    // Tone map to avoid blowout
    finalColor = finalColor / (1.0 + finalColor * 0.25);

    gl_FragColor = vec4(finalColor, 1.0);
}
