/*
Adapted for MasterX from MXVK shaders/G/game_void_warp.glsl.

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

// Black-hole gravitational lens warp at the screen center.




void main(void) {
    vec2 v = vUV - 0.5;
    float r = length(v);
    float pull = 0.06 / (r * r + 0.04);
    vec2 dir = normalize(v + 1e-5);
    vec2 uv = vUV - dir * pull * 0.02;
    vec3 c = texture2D(uTex, uv).rgb;
    float core = smoothstep(0.10, 0.0, r);
    c = mix(c, vec3(0.0), core);
    float ringR = 0.18 + 0.01 * sin(uTime * 1.5);
    float ring = exp(-pow((r - ringR) * 30.0, 2.0));
    c += vec3(0.4, 0.2, 0.7) * ring;
    gl_FragColor = vec4(c, 1.0);
}
