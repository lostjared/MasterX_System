/*
Adapted for MasterX from MXVK shaders/C/codex_vhs_ghost_luma.glsl.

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
    float t = uTime;
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec2 uv = vUV + vec2(sin(vUV.y * 45.0 + t * 3.0) * px.x * 3.0, 0.0);
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    uv += (mouseUV - vUV) * smoothstep(1.0, 0.0, distance(vUV, mouseUV)) * 0.02;
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    vec3 ghost1 = texture2D(uTex, clamp(uv + vec2(px.x * 18.0, 0.0), 0.0, 1.0)).rgb;
    vec3 ghost2 = texture2D(uTex, clamp(uv - vec2(px.x * 33.0, 0.0), 0.0, 1.0)).rgb;
    float l1 = dot(ghost1, vec3(0.299, 0.587, 0.114));
    float l2 = dot(ghost2, vec3(0.299, 0.587, 0.114));
    c += vec3(l1) * vec3(0.10, 0.13, 0.18);
    c += vec3(l2) * vec3(0.11, 0.08, 0.05);
    c *= vec3(1.04, 0.97, 0.9);
    c *= 0.84 + 0.16 * sin(vUV.y * uResolution.y * 3.14159);
    gl_FragColor = vec4(c, 1.0);
}
