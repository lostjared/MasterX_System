/*
Adapted for MasterX from MXVK shaders/W/water_hq_18_storm_surface.glsl.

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
float sharpWave(float x) {
    return sign(sin(x)) * pow(abs(sin(x)), 0.38);
}

void main(void) {
    vec2 p = vUV * vec2(8.0, 6.0);
    float a = sharpWave(dot(p, vec2(1.0, 0.33)) * 2.4 - uTime * 3.2);
    float b = sharpWave(dot(p, vec2(-0.42, 1.0)) * 3.1 + uTime * 2.5);
    float fine = sin(dot(p, vec2(0.71, -0.7)) * 8.0 - uTime * 5.0);
    vec2 disp = vec2(a + fine * 0.18, b - fine * 0.16) * 0.016;
    vec4 src = texture2D(uTex, safeUV(vUV + disp));
    float foam = pow(clamp(a * b * 0.5 + 0.5, 0.0, 1.0), 13.0);
    float flash = pow(max(0.0, sin(uTime * 0.41 + 2.2)), 42.0);
    vec3 rgb = src.rgb * vec3(0.72, 0.82, 0.89);
    rgb += vec3(0.40, 0.54, 0.61) * foam * 0.35 + vec3(0.18, 0.21, 0.24) * flash;
    gl_FragColor = vec4(rgb, texture2D(uTex, vUV).a);
}
