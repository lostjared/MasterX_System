/*
Adapted for MasterX from MXVK shaders/C/codex_glass_mosaic_flow.glsl.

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

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(17.17, 91.71))) * 43758.5453);
}

vec2 mirrorWrap(vec2 p) {
    return abs(fract(p) * 2.0 - 1.0);
}

void main(void) {
    float t = uTime * 0.6;
    vec2 grid = vec2(18.0, 14.0);
    vec2 g = floor(vUV * grid);
    vec2 f = fract(vUV * grid) - 0.5;
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    vec2 mouseCell = floor(mouseUV * grid);
    float mouseFalloff = smoothstep(2.0, 0.0, distance(g, mouseCell));
    float h = hash(g);
    vec2 drift = vec2(sin(t + h * 6.283185), cos(t * 0.8 + h * 5.0));
    vec2 center = (g + 0.5 + drift * 0.22) / grid;
    center += (mouseUV - center) * mouseFalloff * 0.28;
    float bevel = 1.0 - smoothstep(0.34, 0.5, max(abs(f.x), abs(f.y)));
    vec2 refractUv = vUV + (center - vUV) * (0.25 + 0.4 * bevel);
    refractUv += normalize(f + 0.001) * 0.018 * sin(h * 8.0 + t * 3.0);
    vec3 c = texture2D(uTex, mirrorWrap(refractUv)).rgb;
    vec3 shine = vec3(0.8, 0.95, 1.0) * pow(bevel, 6.0) * (0.35 + h * 0.45);
    gl_FragColor = vec4(c * (0.72 + bevel * 0.45) + shine, 1.0);
}
