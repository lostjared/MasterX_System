/*
Adapted for MasterX from MXVK shaders/A/analog.glsl.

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

vec3 analogEffect(vec2 uv) {
    vec3 col = texture2D(uTex, uv).rgb;

    float offset = 0.002;
    col.r = texture2D(uTex, uv + vec2(offset, 0.0)).r;
    col.b = texture2D(uTex, uv - vec2(offset, 0.0)).b;

    float noise = fract(sin(dot(uv.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453);
    col += noise * 0.05;

    float scanline = sin(uv.y * uResolution.y * 3.0 + uTime * 20.0) * 0.05;
    col -= vec3(scanline);

    float vignette = smoothstep(1.0, 0.8, length(uv - 0.5) * 1.5);
    col *= vignette;

    return col;
}

void main(void) {
    vec2 uv = vUV;
    vec3 col = analogEffect(uv);
    gl_FragColor = vec4(col, 1.0);
}
