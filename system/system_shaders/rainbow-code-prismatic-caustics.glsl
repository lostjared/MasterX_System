/*
Adapted for MasterX from MXVK shaders/R/rainbow-code-prismatic-caustics.glsl.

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

// rainbow-code-prismatic-caustics
// Clean refractive caustics with spectral focusing and sub-pixel texture dispersion.













const float TAU = 6.28318530718;
vec2 mirrorUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}
vec3 spectrum(float x) {
    return .5 + .5 * cos(TAU * (x + vec3(0.02, .35, .68)));
}
vec3 aces(vec3 x) {
    x = max(x, 0.0);
    return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0.0, 1.0);
}
float waves(vec2 p) {
    float t = uTime * (.65 + 0.0 * .18);
    float a = sin(dot(p, vec2(18.0, 11.0)) + t * 2.1);
    float b = sin(dot(p, vec2(-13.0, 24.0)) - t * 1.7);
    float c = sin(length(p - vec2(sin(t * .23), cos(t * .19)) * .25) * 31.0 - t * 3.4);
    float d = sin(p.x * 47.0 + sin(p.y * 9.0 - t) * 2.0 + t);
    return a * .38 + b * .29 + c * .22 + d * .11;
}
void main() {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 p = (vUV - .5) * vec2(aspect, 1.0);
    float e = 1.5 / max(uResolution.y, 360.0);
    float h = waves(p), hx = waves(p + vec2(e, 0)), hy = waves(p + vec2(0, e));
    vec2 grad = vec2(hx - h, hy - h) / e;
    vec3 n = normalize(vec3(-grad * .055, 1.0));
    vec2 refractOffset = n.xy * (.025 + 0.0 * .018);
    vec2 uv = mirrorUV(vUV + refractOffset);
    float dispersion = .002 + .008 * 0.0 + .0025 * length(grad);
    vec2 axis = normalize(n.xy + vec2(.0001));
    vec3 src = vec3(texture2D(uTex, mirrorUV(uv + axis * dispersion)).r, texture2D(uTex, uv).g,
                    texture2D(uTex, mirrorUV(uv - axis * dispersion)).b);
    vec3 l = normalize(vec3(-.35, .55, .76));
    float focus = pow(max(dot(n, l), 0.0), 18.0);
    float ridge = pow(clamp(length(grad) * .075, 0.0, 1.0), 1.7);
    vec3 prism = spectrum(h * .16 + dot(p, vec2(.09, .13)) - uTime * .035);
    vec3 result = src * (.70 + .28 * max(n.z, 0.0));
    result += prism * focus * (.35 + 0.0 * .8) + prism * ridge * (.10 + 0.0 * .28);
    result += pow(max(dot(n, normalize(vec3(.6, -.3, .74))), 0.0), 80.0) * .55;
    gl_FragColor = vec4(aces(result * (1.0 + 0.0 * .22)), texture2D(uTex, uv).a);
}
