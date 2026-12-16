/*
Adapted for MasterX from MXVK shaders/R/react_x_spiral_twist.glsl.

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

    vec2 uv = vUV - 0.5;
    float radius = length(uv);
    float angle = atan(uv.y, uv.x);

    float twist = 10.0 + aLow * 20.0;
    float speed = 0.5 + aSmth * 2.0;
    angle += radius * twist + uTime * speed;

    vec2 spiralUV = vec2(cos(angle), sin(angle)) * radius;
    float zoom = 1.0 - aMid * 0.2;
    gl_FragColor = texture2D(uTex, spiralUV * zoom + 0.5);
}
