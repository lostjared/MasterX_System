/*
Adapted for MasterX from MXVK shaders/W/water_hq_14_droplet_lenses.glsl.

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

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
vec2 safeUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}

void main(void) {
    vec2 grid = vec2(8.0, 6.0);
    vec2 id = floor(vUV * grid), cell = fract(vUV * grid) - 0.5;
    vec2 jitter = vec2(hash21(id), hash21(id + 17.3)) - 0.5;
    vec2 d = cell - jitter * 0.45;
    float radius = 0.18 + hash21(id + 5.2) * 0.17;
    float r = length(d);
    float mask = 1.0 - smoothstep(radius - 0.035, radius, r);
    float breathe = 0.88 + 0.12 * sin(uTime * 0.8 + hash21(id) * 6.283);
    vec2 lens = d * (1.0 - breathe * 0.20 * mask) / grid;
    vec2 base = (id + 0.5 + jitter * 0.45) / grid;
    vec2 uv = safeUV(mix(vUV, base + lens, mask));
    vec4 src = texture2D(uTex, uv);
    float rim = smoothstep(radius - 0.055, radius - 0.018, r) *
                (1.0 - smoothstep(radius - 0.018, radius, r));
    gl_FragColor = vec4(src.rgb + vec3(0.18, 0.25, 0.27) * rim, texture2D(uTex, vUV).a);
}
