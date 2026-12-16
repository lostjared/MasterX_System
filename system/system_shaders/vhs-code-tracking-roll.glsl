/*
Adapted for MasterX from MXVK shaders/V/vhs-code-tracking-roll.glsl.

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

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 24.0);
    float scanY = uv.y * max(uResolution.y, 1.0);

    float rollCenter = fract(uTime * 0.13);
    float rollDistance = abs(fract(uv.y - rollCenter + 0.5) - 0.5);
    float rollBand = 1.0 - smoothstep(0.015, 0.09, rollDistance);
    float lineNoise = hash21(vec2(floor(scanY), frame));
    float wobble = sin(scanY * 0.11 + uTime * 7.0) * 0.0015;

    uv.x += wobble + rollBand * (lineNoise - 0.5) * 0.085;
    uv.y = fract(uv.y + (hash21(vec2(frame, 8.0)) - 0.5) * 0.004);
    uv = clamp(uv, 0.001, 0.999);

    vec3 image;
    image.r = texture2D(uTex, uv + vec2(0.0025, 0.0)).r;
    image.g = texture2D(uTex, uv).g;
    image.b = texture2D(uTex, uv - vec2(0.0035, 0.0)).b;

    float snow = hash21(vec2(gl_FragCoord.xy) + frame * 17.0) - 0.5;
    image += snow * (0.035 + rollBand * 0.18);
    image *= 0.94 + 0.06 * sin(scanY * 3.14159265);
    image *= 1.0 - rollBand * 0.22;

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
