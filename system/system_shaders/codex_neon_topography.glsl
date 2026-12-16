/*
Adapted for MasterX from MXVK shaders/C/codex_neon_topography.glsl.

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

float luminance(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main(void) {
    float t = uTime * 0.8;
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec3 src = texture2D(uTex, vUV).rgb;
    float mouseEdge = smoothstep(1.0, 0.0, distance(vUV, mouseUV));
    float l = luminance(src);
    float gx = luminance(texture2D(uTex, vUV + vec2(px.x, 0.0)).rgb) - luminance(texture2D(uTex, vUV - vec2(px.x, 0.0)).rgb);
    float gy = luminance(texture2D(uTex, vUV + vec2(0.0, px.y)).rgb) - luminance(texture2D(uTex, vUV - vec2(0.0, px.y)).rgb);
    float edge = smoothstep(0.04, 0.28, length(vec2(gx, gy)));
    float bands = smoothstep(0.88, 1.0, sin((l + vUV.y * 0.7) * 55.0 - t * 3.0) * 0.5 + 0.5);
    vec3 neon = 0.55 + 0.45 * cos(vec3(0.0, 2.2, 4.4) + l * 8.0 + t);
    vec3 c = src * 0.42 + neon * (bands * 0.55 + edge * 0.85);
    c += mouseEdge * vec3(0.1, 0.04, 0.14);
    gl_FragColor = vec4(c, 1.0);
}
