/*
Adapted for MasterX from MXVK shaders/W/wlight.glsl.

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
    float speed = 1.5;
    float amplitude = 0.02;
    float frequency = 6.0;
    float twist = 8.0;

    vec2 vortexCenter = vec2(-0.5, 1.5);
    vec2 adjustedTC = vUV - vortexCenter;
    float angle = atan(adjustedTC.y, adjustedTC.x);
    float radius = length(adjustedTC);
    float vortex = sin(twist * angle + radius * frequency - uTime * speed) * amplitude * radius;

    vec2 vortexDistortedTC = vUV + normalize(adjustedTC) * vortex;

    float whirlSpeed = 2.0;
    float whirlFrequency = 8.0;
    float whirlAmplitude = 0.03;
    float whirlScale = 0.5 + 0.5 * sin(uTime * whirlSpeed);
    vec2 whirlCenter = vec2(0.5, 0.5);
    vec2 whirlAdjustedTC = (vUV - whirlCenter) * whirlScale;
    float whirlAngle = atan(whirlAdjustedTC.y, whirlAdjustedTC.x);
    float whirlRadius = length(whirlAdjustedTC);
    float whirlDistortion = sin(whirlFrequency * whirlAngle + whirlRadius * whirlFrequency - uTime * whirlSpeed) * whirlAmplitude;

    vec2 whirlDistortedTC = vUV + normalize(whirlAdjustedTC) * whirlDistortion;

    vec4 originalColor = texture2D(uTex, vUV);
    vec4 vortexColor = texture2D(uTex, vortexDistortedTC);
    vec4 whirlColor = texture2D(uTex, whirlDistortedTC);

    float lightEffect = sin(whirlRadius * 10.0 - uTime * 5.0) * 0.5 + 0.5;

    vec3 rainbow = vec3(
        sin(uTime + 0.0) * 0.5 + 0.5,
        sin(uTime + 2.094) * 0.5 + 0.5,
        sin(uTime + 4.188) * 0.5 + 0.5
    );
    vec4 rainbowLight = vec4(rainbow, 1.0) * lightEffect;

    gl_FragColor = mix(originalColor, mix(vortexColor, whirlColor, 0.5), 0.6 + 0.4 * sin(uTime));
    gl_FragColor += rainbowLight * (1.0 - lightEffect) * 0.3;
}
