/*
Adapted for MasterX from MXVK shaders/W/water_hq_03_rain_ripples.glsl.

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

vec2 rainLayer(vec2 uv, float scale, float seed) {
    vec2 p = uv * scale;
    vec2 id = floor(p);
    vec2 f = fract(p) - 0.5;
    float rnd = hash21(id + seed);
    vec2 center = vec2(hash21(id + seed + 3.1), hash21(id + seed + 8.7)) - 0.5;
    vec2 d = f - center * 0.65;
    float age = fract(uTime * (0.28 + rnd * 0.18) + rnd);
    float r = length(d);
    float ring = exp(-90.0 * abs(r - age * 0.48)) * (1.0 - age);
    return normalize(d + vec2(1e-5)) * ring / scale;
}

void main(void) {
    vec2 ripple = rainLayer(vUV, 7.0, 1.0) + rainLayer(vUV + 0.17, 11.0, 19.0);
    vec4 src = texture2D(uTex, safeUV(vUV + ripple * 0.72));
    float sparkle = clamp(length(ripple) * 36.0, 0.0, 1.0);
    gl_FragColor = vec4(src.rgb + vec3(0.10, 0.15, 0.18) * sparkle, texture2D(uTex, vUV).a);
}
