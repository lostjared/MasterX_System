/*
Adapted for MasterX from MXVK shaders/R/react_x_vert_warp.glsl.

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
    float aPk   = clamp(0.0, 0.0, 1.0);
    float aRms  = clamp(0.0,  0.0, 1.0);

    float amplitude = aLow * 3.0 + 0.2;
    float distFromCenter = abs(vUV.y - 0.5);
    vec2 distorted_tc = vUV;
    float warpFreq = 1.0 + aMid * 4.0;
    distorted_tc.y += amplitude * (0.5 - distFromCenter) * distFromCenter * sin(uTime * warpFreq);
    distorted_tc.x += aPk * 0.05 * sin(vUV.y * 30.0 + uTime * 8.0);
    distorted_tc = clamp(distorted_tc, vec2(0.0), vec2(1.0));
    gl_FragColor = texture2D(uTex, distorted_tc);
}
