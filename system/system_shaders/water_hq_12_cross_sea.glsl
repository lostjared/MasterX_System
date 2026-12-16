/*
Adapted for MasterX from MXVK shaders/W/water_hq_12_cross_sea.glsl.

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

void main(void) {
    vec2 p = (vUV - 0.5) * 8.0;
    vec2 d1 = normalize(vec2(1.0, 0.72));
    vec2 d2 = normalize(vec2(-0.84, 1.0));
    float a = sin(dot(p, d1) * 4.1 - uTime * 2.0);
    float b = sin(dot(p, d2) * 5.3 + uTime * 2.35);
    float interference = a * b;
    vec2 offset = (d1 * a + d2 * b) * 0.012 + vec2(d1.y, -d1.x) * interference * 0.004;
    vec4 src = texture2D(uTex, safeUV(vUV + offset));
    float crest = pow(clamp(interference * 0.5 + 0.5, 0.0, 1.0), 10.0);
    vec3 rgb = src.rgb * (0.96 + crest * 0.08) + vec3(0.12, 0.25, 0.30) * crest * 0.24;
    gl_FragColor = vec4(rgb, texture2D(uTex, vUV).a);
}
