/*
Adapted for MasterX from MXVK shaders/G/game_ant_hypno_lens.glsl.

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

// Hypno lens — very mild radial barrel + brightness ring (gameplay-safe).




void main(void) {
    vec2 p = vUV - 0.5;
    float r = length(p);
    float k = 1.0 + 0.14 * r * r;
    vec2 uv = p / k + 0.5;
    vec3 c = texture2D(uTex, uv).rgb;
    float ring = sin(r * 22.0 - uTime * 0.8) * 0.5 + 0.5;
    ring = smoothstep(0.65, 1.0, ring) * smoothstep(0.6, 0.1, r);
    c += vec3(0.7, 0.55, 1.10) * ring * 0.45;
    gl_FragColor = vec4(c, 1.0);
}
