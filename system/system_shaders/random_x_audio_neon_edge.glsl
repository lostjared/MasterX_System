/*
Adapted for MasterX from MXVK shaders/R/random_x_audio_neon_edge.glsl.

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

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0/3.0, 1.0/3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

void main(void) {
    vec2 ts = 1.0 / uResolution;

    // Edge detection kernel - bass thickens edges
    float edgeScale = 1.0 + 0.0 * 3.0;
    vec2 off = ts * edgeScale;

    vec3 tl = texture2D(uTex, vUV + vec2(-off.x, -off.y)).rgb;
    vec3 t  = texture2D(uTex, vUV + vec2(0.0, -off.y)).rgb;
    vec3 tr = texture2D(uTex, vUV + vec2(off.x, -off.y)).rgb;
    vec3 l  = texture2D(uTex, vUV + vec2(-off.x, 0.0)).rgb;
    vec3 r  = texture2D(uTex, vUV + vec2(off.x, 0.0)).rgb;
    vec3 bl = texture2D(uTex, vUV + vec2(-off.x, off.y)).rgb;
    vec3 b  = texture2D(uTex, vUV + vec2(0.0, off.y)).rgb;
    vec3 br = texture2D(uTex, vUV + vec2(off.x, off.y)).rgb;

    vec3 gx = -tl - 2.0*l - bl + tr + 2.0*r + br;
    vec3 gy = -tl - 2.0*t - tr + bl + 2.0*b + br;
    float edge = length(gx) + length(gy);

    // Mids control neon brightness
    float neonBright = 1.5 + 0.0 * 3.0;
    edge *= neonBright;

    // Hue cycles with time and smooth amp
    float hue = fract(uTime * 0.1 + 0.0 * 0.5);
    vec3 neonColor = hsv2rgb(vec3(hue, 0.9, 1.0));

    vec3 original = texture2D(uTex, vUV).rgb;

    // RMS controls blend between original and neon edges
    float blend = 0.3 + 0.0 * 0.5;
    vec3 col = mix(original * 0.3, neonColor * edge, blend);

    // Peak glow
    col += smoothstep(0.6, 1.0, 0.0) * neonColor * 0.3;

    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
