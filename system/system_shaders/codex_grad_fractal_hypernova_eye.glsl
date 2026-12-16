/*
Adapted for MasterX from MXVK shaders/C/codex_grad_fractal_hypernova_eye.glsl.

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

vec3 palette(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (vec3(0.03, 0.39, 0.76) + t));
}

void main(void) {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec2 mouseP = mouseUV * 2.0 - 1.0;
    mouseP.x *= aspect;
    p -= mouseP * 0.10;
    float r = length(p) + 1e-4;
    float a = atan(p.y, p.x);
    vec2 dir = vec2(cos(a), sin(a));
    float iris = sin(a * 18.0 + log(r) * 4.0 - uTime * 2.2);
    vec2 z = vec2(cos(a + iris * 0.16), sin(a + iris * 0.16)) * (0.28 / r);
    float flare = 0.0;
    for (int i = 0; i < 5; ++i) {
        z = abs(fract(z) * 2.0 - 1.0);
        flare += pow(abs(sin((z.x + z.y) * 6.0 + uTime)), 12.0) * 0.12;
        z *= 1.28;
    }
    z += (mouseP - p) * 0.04 * smoothstep(1.35, 0.0, length(p - mouseP));
    vec2 uv = abs(fract(z / vec2(aspect, 1.0) + 0.5) * 2.0 - 1.0);
    vec3 tex = texture2D(uTex, uv).rgb;
    vec3 grad = palette(dot(dir, vec2(0.12, 0.08)) + r + flare - uTime * 0.06);
    float core = pow(max(0.0, 1.0 - r * 2.7), 3.0);
    gl_FragColor = vec4(mix(tex, grad, 0.75) + grad * (flare + core) * 0.85, 1.0);
}
