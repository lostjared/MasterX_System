/*
Adapted for MasterX from MXVK shaders/C/codex_fractal_orchid.glsl.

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

vec2 mirrorWrap(vec2 p) {
    return abs(fract(p) * 2.0 - 1.0);
}

mat2 rot(float a) {
    float s = sin(a), c = cos(a);
    return mat2(c, -s, s, c);
}

void main(void) {
    float t = uTime * 0.42;
    vec2 p = (vUV - 0.5) * 2.0;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= uResolution.x / max(uResolution.y, 1.0);
    p -= mouseP * 0.08;
    vec2 z = p;
    float trap = 10.0;
    for (int i = 0; i < 9; ++i) {
        z = abs(z) / max(dot(z, z), 0.18) - vec2(0.72 + 0.08 * sin(t), 0.48);
        z *= rot(0.35 + sin(t + float(i)) * 0.18);
        trap = min(trap, abs(z.x) + abs(z.y));
    }
    vec2 uv = mirrorWrap(vUV + z * 0.025);
    uv += (mouseP - p) * 0.02 * exp(-length(p - mouseP) * 2.5);
    vec3 src = texture2D(uTex, uv).rgb;
    float petals = exp(-trap * 3.2);
    vec3 orchid = 0.5 + 0.5 * cos(vec3(0.7, 2.0, 4.8) + petals * 5.0 + t * 2.0);
    vec3 c = mix(src * 0.65, src * orchid + orchid * 0.35, petals);
    gl_FragColor = vec4(c, 1.0);
}
