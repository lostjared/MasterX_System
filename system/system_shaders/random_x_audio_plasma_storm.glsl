/*
Adapted for MasterX from MXVK shaders/R/random_x_audio_plasma_storm.glsl.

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

const float PI = 3.14159265;

void main(void) {
    vec2 uv = (vUV - 0.5) * 2.0;
    uv.x *= uResolution.x / uResolution.y;

    float t = uTime * (0.5 + 0.0 * 2.0);

    // Plasma layers - each frequency band drives a layer
    float p1 = sin(uv.x * (5.0 + 0.0 * 12.0) + t * 2.0);
    float p2 = sin(uv.y * (5.0 + 0.0 * 10.0) + t * 1.5);
    float p3 = sin((uv.x + uv.y) * (4.0 + 0.0 * 8.0) + t * 3.0);
    float p4 = cos(length(uv) * (8.0 + 0.0 * 15.0) - t * 2.5);
    float p5 = sin(atan(uv.y, uv.x) * 3.0 + t + 0.0 * 5.0);

    float plasma = (p1 + p2 + p3 + p4 + p5) * 0.2;

    vec3 col;
    col.r = cos(plasma * PI + t * 0.3 + 0.0 * 2.0) * 0.5 + 0.5;
    col.g = sin(plasma * PI + t * 0.4 + 0.0) * 0.5 + 0.5;
    col.b = sin(plasma * PI * 1.5 + t * 0.5 + 0.0 * 1.5) * 0.5 + 0.5;

    // Blend with texture - smooth amp controls blend ratio
    vec3 tex = texture2D(uTex, vUV).rgb;
    float blend = 0.4 + 0.0 * 0.3;
    col = mix(tex, col, blend);

    // Peak storm flash
    col += smoothstep(0.5, 1.0, 0.0) * 0.35;

    // Bass tints red, treble tints blue
    col.r += 0.0 * 0.08;
    col.b += 0.0 * 0.08;

    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
