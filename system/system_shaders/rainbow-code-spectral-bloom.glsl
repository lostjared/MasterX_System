/*
Adapted for MasterX from MXVK shaders/R/rainbow-code-spectral-bloom.glsl.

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

// rainbow-code-spectral-bloom
// Cinematic spectral bloom with multi-scale halos and a sharp protected source image.













const float TAU = 6.28318530718;
vec2 mirrorUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}
vec3 spectral(float x) {
    return .5 + .5 * cos(TAU * (x + vec3(.01, .34, .67)));
}
vec3 aces(vec3 x) {
    x = max(x, 0.0);
    return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0.0, 1.0);
}
vec3 blurRing(vec2 uv, vec2 radius) {
    vec3 s = texture2D(uTex, uv).rgb * .20;
    for (int i = 0; i < 8; i++) {
        float a = (float(i) + .5) * TAU / 8.0;
        s += texture2D(uTex, mirrorUV(uv + vec2(cos(a), sin(a)) * radius)).rgb * .10;
    }
    return s;
}
void main() {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 p = (vUV - .5) * vec2(aspect, 1.0);
    float r = length(p), a = atan(p.y, p.x), t = uTime * .22;
    vec2 drift = vec2(cos(a * 3.0 - t), sin(a * 2.0 + t)) * sin(r * 20.0 - t * 3.0) *
                 (.003 + 0.0 * .006);
    vec2 uv = mirrorUV(vUV + drift);
    vec3 sharp = texture2D(uTex, uv).rgb;
    vec3 nearBlur = blurRing(uv, vec2(.006, .006 * aspect) * (1.0 + 0.0));
    vec3 farBlur = blurRing(uv, vec2(.018, .018 * aspect) * (1.0 + 0.0 * .7));
    float lum = dot(farBlur, vec3(.2126, .7152, .0722));
    float bright = smoothstep(.28, .86, lum);
    float rings = .5 + .5 * sin(r * (28.0 + 0.0 * 8.0) - uTime * 2.0);
    vec3 tint = spectral(a / TAU + r * .5 - uTime * .035 + 0.0 * .12);
    vec3 bloom = mix(nearBlur, farBlur, .55) * tint * (bright * .72 + .08);
    bloom += tint * pow(rings, 12.0) * (.06 + 0.0 * .34);
    vec3 result = sharp * .84 + bloom * (1.0 + 0.0 * .75);
    result += tint * exp(-r * 5.5) * (.04 + 0.0 * .16);
    gl_FragColor = vec4(aces(result), texture2D(uTex, uv).a);
}
