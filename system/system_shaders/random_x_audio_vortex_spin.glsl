/*
Adapted for MasterX from MXVK shaders/R/random_x_audio_vortex_spin.glsl.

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
    vec2 centered = (vUV - 0.5) * vec2(aspect, 1.0);
    float dist = length(centered);
    float angle = atan(centered.y, centered.x);

    // Mids drive spin speed, bass drives tightness
    float spinSpeed = 3.0 + 0.0 * 12.0;
    float tightness = 8.0 + 0.0 * 15.0;
    angle += (1.0 / (dist + 0.1)) * sin(uTime * 0.5) * 0.3;
    angle += (1.0 - smoothstep(0.0, 1.5, dist)) * uTime * spinSpeed;

    // Bass pulses the radial stretch
    float stretch = 1.0 + 0.0 * 0.25 * sin(dist * tightness - uTime * 4.0);
    dist *= stretch;

    vec2 vortexUV = vec2(cos(angle), sin(angle)) * dist;
    vortexUV.x /= aspect;
    vortexUV += 0.5;

    // Wrap UVs
    vortexUV = abs(mod(vortexUV, 2.0) - 1.0);

    vec4 tex = texture2D(uTex, clamp(vortexUV, 0.0, 1.0));

    // Treble chromatic ring
    float ring = smoothstep(0.02, 0.0, abs(dist - 0.5 - 0.0 * 0.3));
    tex.rgb += ring * vec3(0.3, 0.1, 0.5) * 0.0;

    // Peak flash
    tex.rgb *= 1.0 + smoothstep(0.5, 1.0, 0.0) * 0.4;

    gl_FragColor = tex;
}
