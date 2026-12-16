/*
Adapted for MasterX from MXVK shaders/W/water_hq_06_pool_caustics.glsl.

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

vec2 safeUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}
float caustic(vec2 p) {
    float t = uTime * 0.65;
    vec2 q = p * 22.0;
    float x = sin(q.x + sin(q.y * 0.73 + t) * 2.2 + t);
    float y = sin(q.y + sin(q.x * 0.61 - t * 1.2) * 2.0 - t * 0.8);
    float z = sin((q.x + q.y) * 0.57 + t * 1.4);
    return pow(clamp(1.0 - abs(x + y + z) * 0.31, 0.0, 1.0), 5.0);
}

void main(void) {
    float e = 0.002;
    float c = caustic(vUV);
    vec2 grad = vec2(caustic(vUV + vec2(e, 0)) - c, caustic(vUV + vec2(0, e)) - c);
    vec4 src = texture2D(uTex, safeUV(vUV + grad * 0.035));
    vec3 rgb = src.rgb * (0.92 + c * 0.30) + vec3(0.02, 0.13, 0.18) * c;
    gl_FragColor = vec4(rgb, texture2D(uTex, vUV).a);
}
