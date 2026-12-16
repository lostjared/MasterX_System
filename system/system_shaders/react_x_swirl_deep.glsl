/*
Adapted for MasterX from MXVK shaders/R/react_x_swirl_deep.glsl.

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

void main(void) {
    float aLow  = clamp(0.0,  0.0, 1.0);
    float aMid  = clamp(0.0,  0.0, 1.0);
    float aSmth = clamp(0.0, 0.0, 1.0);

    vec2 center = vec2(0.5);
    vec2 uv = vUV - center;
    float dist = length(uv);
    float angle = uTime * (1.0 + aSmth * 3.0) + dist * (5.0 + aLow * 15.0);
    float s = sin(angle), c = cos(angle);

    uv = vec2(uv.x * c - uv.y * s, uv.x * s + uv.y * c);

    float zoom = 1.0 + aMid * 0.3;
    uv *= zoom;
    uv += center;

    gl_FragColor = texture2D(uTex, uv);
}
