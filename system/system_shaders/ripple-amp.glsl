/*
Adapted for MasterX from MXVK shaders/R/ripple-amp.glsl.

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

float hash(float n) {
    return fract(sin(n) * 43758.5453123);
}

void main(void) {
    float yPos = gl_FragCoord.y / uResolution.y;
    float xPos = gl_FragCoord.x / uResolution.x;

    // Random phase per scanline
    float rndY = hash(floor(yPos * 200.0));
    float rndX = hash(floor(xPos * 150.0));

    // Faster wave motion
    float waveY = sin(yPos * (10.0 + rndY * 5.0) + uTime * (4.0 + rndX * 2.0));
    float waveX = cos(xPos * (8.0 + rndX * 4.0) + uTime * (3.0 + rndY * 2.0));

    // Slightly higher amplitude, with randomized modulation
    float amplitude = 0.025 + 0.015 * hash(floor(uTime * 0.5));
    vec2 offset = vec2(waveX, waveY) * amplitude;

    vec2 coord = clamp(vUV + offset, 0.001, 0.999);
    gl_FragColor = texture2D(uTex, coord);
}
