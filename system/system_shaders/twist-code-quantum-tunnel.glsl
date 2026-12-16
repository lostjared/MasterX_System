/*
Adapted for MasterX from MXVK shaders/T/twist-code-quantum-tunnel.glsl.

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
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float bands = 18.0;
    float shell = floor((-log(r) * 1.4 + uTime * 1.8) * bands) / bands;
    float sector = floor((a / TAU + 0.5) * 16.0) / 16.0;
    float jump = sin(shell * 37.0 + sector * 61.0 + uTime * 5.0);
    float qa = a + 1.1 / r + shell * 2.6 + jump * 0.22;
    vec2 uv0 = fract(vec2(qa / TAU * 3.0 + shell, shell + sector * 4.0));
    vec2 uv1 = fract(vec2(-qa / TAU * 2.0 + shell, shell * 1.17 - sector * 3.0));
    vec4 c0 = texture2D(uTex, uv0);
    vec4 c1 = texture2D(uTex, uv1);
    float gate = step(0.0, jump);
    vec3 rgb = mix(c0.rgb, c1.bgr, 0.3 + gate * 0.35);
    rgb *= 0.75 + 0.35 * abs(jump);
    gl_FragColor = vec4(rgb, c0.a);
}
