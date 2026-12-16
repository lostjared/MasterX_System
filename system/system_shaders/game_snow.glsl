/*
Adapted for MasterX from MXVK shaders/G/game_snow.glsl.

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

// Snow falling - soft white flakes, light density.




float h21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float total = 0.0;
    for (int layer = 0; layer < 3; ++layer) {
        float scale = 30.0 + float(layer) * 25.0;
        float speed = 0.15 + float(layer) * 0.10;
        vec2 uv = vUV * vec2(uResolution.x / uResolution.y, 1.0) * scale;
        uv.x += sin(uv.y * 0.5 + uTime) * 0.3;
        uv.y += uTime * speed * 10.0;
        vec2 cell = floor(uv);
        vec2 f = fract(uv) - 0.5;
        float r = h21(cell);
        float flake = smoothstep(0.18, 0.0, length(f)) * step(0.96, r);
        total += flake * (1.0 - 0.2 * float(layer));
    }
    c += vec3(total) * 0.55;
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
