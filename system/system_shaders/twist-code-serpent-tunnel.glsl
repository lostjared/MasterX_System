/*
Adapted for MasterX from MXVK shaders/T/twist-code-serpent-tunnel.glsl.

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

const float TAU = 6.28318530718;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 center = vec2(0.5) + vec2(sin(uTime * 0.73), cos(uTime * 0.91)) * 0.11;
    vec2 p = (vUV - center) * ar;
    p += vec2(sin(p.y * 9.0 + uTime * 2.7), cos(p.x * 8.0 - uTime * 2.2)) * 0.055;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float coil = sin(-log(r) * 15.0 + a * 6.0 - uTime * 9.0);
    a += 1.05 / r + coil * 0.3 + uTime * 0.8;
    vec2 uv = vec2(fract(a / TAU * 3.0 - log(r) * 0.7),
                   fract(-log(r) * 0.9 + coil * 0.1 + uTime * 0.55));
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv + vec2(coil, -coil) * 0.055));
    float scales = pow(abs(coil), 2.0);
    gl_FragColor = vec4(mix(c0.rgb, c1.gbr, 0.25 + scales * 0.35) * (0.7 + scales * 0.5), c0.a);
}
