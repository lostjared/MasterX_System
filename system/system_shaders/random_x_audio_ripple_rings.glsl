/*
Adapted for MasterX from MXVK shaders/R/random_x_audio_ripple_rings.glsl.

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
    float aspect = uResolution.x / uResolution.y;
    vec2 uv = (vUV - 0.5) * vec2(aspect, 1.0);
    float dist = length(uv);

    // Bass spawns outward ripple rings
    float ringSpeed = 4.0 + 0.0 * 8.0;
    float ringFreq = 20.0 + 0.0 * 30.0;
    float ripple = sin(dist * ringFreq - uTime * ringSpeed) * exp(-dist * 2.0);

    // Mids add angular wobble to the rings
    float angle = atan(uv.y, uv.x);
    ripple += 0.0 * 0.3 * sin(angle * 4.0 + uTime * 2.0) * exp(-dist * 3.0);

    // Apply ripple displacement
    float displacement = ripple * (0.02 + 0.0 * 0.04);
    vec2 rippleUV = vUV + normalize(uv + 0.001) * displacement;
    rippleUV = clamp(rippleUV, 0.0, 1.0);

    vec4 tex = texture2D(uTex, rippleUV);

    // Treble adds bright ring outlines
    float ringLine = abs(sin(dist * ringFreq * 0.5 - uTime * ringSpeed * 0.5));
    ringLine = smoothstep(0.95, 1.0, ringLine) * 0.0 * 0.5;
    tex.rgb += ringLine * vec3(0.5, 0.8, 1.0);

    // RMS brightness
    tex.rgb *= 1.0 + 0.0 * 0.3;

    // Peak flash
    tex.rgb += smoothstep(0.6, 1.0, 0.0) * 0.2;

    gl_FragColor = tex;
}
