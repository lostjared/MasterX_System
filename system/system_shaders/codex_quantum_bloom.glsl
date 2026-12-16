/*
Adapted for MasterX from MXVK shaders/C/codex_quantum_bloom.glsl.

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
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec2 p = vUV - 0.5;
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    p -= mouseP * 0.08;
    float t = uTime;
    float pulse = 0.5 + 0.5 * sin(t * 1.7 + length(p) * 20.0);
    vec2 dir = normalize(p + vec2(0.0001));
    vec3 c = texture2D(uTex, vUV).rgb * 0.55;
    vec3 bloom = vec3(0.0);
    for (int i = 1; i <= 8; ++i) {
        float f = float(i);
        vec2 o = dir * px * f * (5.0 + pulse * 14.0);
        bloom += texture2D(uTex, clamp(vUV + o, 0.0, 1.0)).rgb / f;
        bloom += texture2D(uTex, clamp(vUV - o, 0.0, 1.0)).rgb / f;
    }
    bloom *= 0.16;
    vec3 tint = 0.6 + 0.4 * cos(vec3(0.0, 2.0, 4.0) + t + pulse * 3.0);
    float halo = pow(max(0.0, 1.0 - length(p) * 1.7), 2.2);
    c += bloom * tint * 1.7 + tint * halo * 0.18;
    c += texture2D(uTex, clamp(vUV + (mouseP - p) * 0.02, 0.0, 1.0)).rgb * smoothstep(1.25, 0.0, length(p - mouseP)) * 0.18;
    c = mix(c, 1.0 - c, smoothstep(0.92, 1.0, pulse) * 0.18);
    gl_FragColor = vec4(c, 1.0);
}
