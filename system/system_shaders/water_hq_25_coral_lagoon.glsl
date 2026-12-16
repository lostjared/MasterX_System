/*
Adapted for MasterX from MXVK shaders/W/water_hq_25_coral_lagoon.glsl.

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

vec2 safeUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}
float lagoon(vec2 p) {
    float t = uTime * 0.48;
    float a = sin(p.x * 17.0 + sin(p.y * 9.0 - t) * 2.4 + t);
    float b = sin(p.y * 20.0 + sin(p.x * 8.0 + t) * 2.1 - t * 1.2);
    return a + b + 0.45 * sin((p.x - p.y) * 29.0 + t * 1.7);
}

void main(void) {
    float e = 0.002;
    float h = lagoon(vUV);
    vec2 grad = vec2(lagoon(vUV + vec2(e, 0)) - h, lagoon(vUV + vec2(0, e)) - h) / e;
    vec4 src = texture2D(uTex, safeUV(vUV + grad * 0.00055));
    float caustic = pow(clamp(1.0 - abs(h) * 0.28, 0.0, 1.0), 6.0);
    float shallows = 1.0 - smoothstep(0.0, 1.0, vUV.y);
    vec3 tint = mix(vec3(0.78, 0.96, 1.02), vec3(0.92, 1.02, 0.96), shallows);
    vec3 rgb = src.rgb * tint + vec3(0.08, 0.19, 0.16) * caustic * (0.20 + shallows * 0.16);
    gl_FragColor = vec4(rgb, texture2D(uTex, vUV).a);
}
