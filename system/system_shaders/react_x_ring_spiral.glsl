/*
Adapted for MasterX from MXVK shaders/R/react_x_ring_spiral.glsl.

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
    float aLow  = clamp(0.0,  0.0, 1.0);
    float aMid  = clamp(0.0,  0.0, 1.0);
    float aHigh = clamp(0.0, 0.0, 1.0);
    float aPk   = clamp(0.0, 0.0, 1.0);
    float aSmth = clamp(0.0, 0.0, 1.0);
    float aRms  = clamp(0.0,  0.0, 1.0);

    vec2 center = vec2(0.5);
    vec2 uv = vUV - center;
    float dist = length(uv);
    float angle = atan(uv.y, uv.x);

    float numRings = 6.0 + aLow * 8.0;
    float ringPhase = dist * numRings - uTime * (1.0 + aSmth * 3.0);
    float ringMask = 0.5 + 0.5 * sin(ringPhase * 6.28318);

    float spiralSpeed = 1.0 + aRms * 3.0;
    float spiralTwist = 5.0 + aMid * 10.0;
    float spiralAngle = angle + dist * spiralTwist + uTime * spiralSpeed;
    float s = sin(spiralAngle), c = cos(spiralAngle);
    vec2 warpUV = center + vec2(uv.x * c - uv.y * s, uv.x * s + uv.y * c) * (1.0 + aPk * 0.2);

    vec4 tex = texture2D(uTex, warpUV);

    float hue = fract(angle / 6.28318 + dist * 2.0 + uTime * 0.1 + aHigh * 0.5);
    vec3 rainbowColor = rainbow(hue);

    float rainbowMix = ringMask * (0.3 + aPk * 0.4);
    vec3 finalColor = mix(tex.rgb, rainbowColor, rainbowMix);

    finalColor *= 1.0 + aPk * 0.5;
    finalColor = mix(finalColor,
                     finalColor * vec3(1.0 + aLow * 0.2, 1.0 + aMid * 0.15, 1.0 + aHigh * 0.2),
                     aSmth);

    gl_FragColor = vec4(finalColor, 1.0);
}
