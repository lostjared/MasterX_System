/*
Adapted for MasterX from MXVK shaders/W/water_hq_10_calm_lake.glsl.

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
    float t = uTime * 0.32;
    float longWave = sin(vUV.x * 14.0 + t) * 0.0045;
    float microWave = sin(vUV.x * 47.0 - vUV.y * 9.0 - t * 2.1) * 0.0018;
    microWave += sin(vUV.x * 29.0 + vUV.y * 13.0 + t * 1.4) * 0.0012;
    vec2 uv = safeUV(vUV + vec2(longWave + microWave, microWave * 0.45));
    vec4 sharp = texture2D(uTex, uv);
    vec3 soft = (texture2D(uTex, safeUV(uv + vec2(0.0025, 0))).rgb +
                 texture2D(uTex, safeUV(uv - vec2(0.0025, 0))).rgb) *
                0.5;
    float shimmer = pow(max(0.0, sin(vUV.x * 47.0 - t * 2.1)), 24.0);
    vec3 rgb = mix(sharp.rgb, soft, 0.18) * vec3(0.94, 0.99, 1.02);
    rgb += vec3(0.14, 0.19, 0.20) * shimmer * 0.18;
    gl_FragColor = vec4(rgb, texture2D(uTex, vUV).a);
}
