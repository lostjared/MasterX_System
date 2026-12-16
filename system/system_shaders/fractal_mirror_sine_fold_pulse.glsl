/*
Adapted for MasterX from MXVK shaders/F/fractal_mirror_sine_fold_pulse.glsl.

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

vec2 mirror(vec2 uv) {
    return abs(mod(uv, 2.0) - 1.0);
}

vec2 sineFold(vec2 uv, float t, float strength, int iters) {
    vec2 p = uv;
    for (int i = 0; i < iters; i++) {
        float fi = float(i);
        p.x += strength * sin(p.y * (6.0 + fi * 2.3) + t * (0.9 + fi * 0.4));
        p.y += strength * cos(p.x * (5.0 + fi * 1.7) + t * (1.1 + fi * 0.3));
        p = fract(p);
    }
    return p;
}

void main(void) {
    float aLow = clamp(0.0, 0.0, 1.0);
    float aMid = clamp(0.0, 0.0, 1.0);
    float aHigh = clamp(0.0, 0.0, 1.0);
    float aPk = clamp(0.0, 0.0, 1.0);
    float t = uTime;

    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    float pulse = 1.0 + 0.3 * aLow * sin(t * 3.5);
    uv = (uv - 0.5) * pulse + 0.5;

    float strength = 0.03 + 0.05 * aMid;
    int iters = 4 + int(aPk * 4.0);
    uv = sineFold(uv, t, strength, iters);
    uv = mirror(uv);

    vec4 tex = texture2D(uTex, uv);
    tex.rgb *= 1.0 + aPk * 0.6;
    tex.rgb = mix(tex.rgb, tex.rgb * vec3(1.2, 0.95, 1.1 + aHigh * 0.2), aPk);
    gl_FragColor = tex;
}
