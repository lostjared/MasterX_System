/*
Adapted for MasterX from MXVK shaders/R/random_x_audio_diamond_pulse.glsl.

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

void main(void) {
    float aspect = uResolution.x / uResolution.y;
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    vec2 ap = abs(p);

    // Diamond distance
    float diamond = ap.x + ap.y;

    // Bass pulses diamond rings
    float ringFreq = 8.0 + 0.0 * 20.0;
    float rings = sin(diamond * ringFreq - uTime * (2.0 + 0.0 * 5.0));
    rings = smoothstep(0.0, 0.3, rings);

    // Mids rotate the diamond pattern
    float ca = uTime * (0.3 + 0.0 * 1.5);
    float cc = cos(ca), ss = sin(ca);
    vec2 rp = vec2(cc * p.x - ss * p.y, ss * p.x + cc * p.y);
    float diamond2 = abs(rp.x) + abs(rp.y);

    // Sample texture with diamond distortion
    float warp = rings * (0.03 + 0.0 * 0.05);
    vec2 uv = vUV + normalize(p + 0.001) * warp;
    uv = clamp(uv, 0.0, 1.0);

    vec4 tex = texture2D(uTex, uv);

    // Treble adds diamond edge glow
    float edge = fract(diamond * 4.0 + uTime * 0.5);
    edge = smoothstep(0.45, 0.5, edge) - smoothstep(0.5, 0.55, edge);
    vec3 glow = vec3(0.8, 0.3, 1.0) * edge * 0.0 * 2.0;
    tex.rgb += glow;

    // Peak brightness flash
    tex.rgb += smoothstep(0.6, 1.0, 0.0) * 0.2;

    // Smooth amp warmth
    tex.rgb *= 1.0 + 0.0 * 0.15;

    gl_FragColor = vec4(clamp(tex.rgb, 0.0, 1.0), 1.0);
}
