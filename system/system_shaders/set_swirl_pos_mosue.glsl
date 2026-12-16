/*
Adapted for MasterX from MXVK shaders/S/set_swirl_pos_mosue.glsl.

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

vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    vec2 ar = vec2(1.0, uResolution.y / uResolution.x);
    vec2 iar = vec2(1.0, uResolution.x / uResolution.y);
    vec2 m = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.5) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / uResolution) : vec2(0.5);
    vec2 p = (vUV - m) * ar;
    float r = length(p);
    float r0 = 0.35;
    float k = 2.5 + 1.5 * sin(uTime * 0.5);
    float t = k * (r0 - r);
    float c = cos(t), s = sin(t);
    vec2 pr = mat2(c, -s, s, c) * p;
    vec2 tcoord = m + pr * iar;

    vec2 uv = tcoord * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float wave = sin(uv.x * 10.0 + uTime * 2.0) * 0.1;
    float angle = atan(uv.y + wave, uv.x) + uTime * 2.0;

    vec3 rc = rainbow(fract(angle / (2.0 * 3.1415926535)));
    vec4 tex = texture2D(uTex, tcoord);
    float w = smoothstep(r0, 0.0, r);
    vec3 col = mix(tex.rgb, rc, 0.5 * w);

    gl_FragColor = vec4(col, tex.a);
}
