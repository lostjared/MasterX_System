/*
Adapted for MasterX from MXVK shaders/G/game_ant_gem_bump.glsl.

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

// Gem bump — fake bump-map highlight using luminance gradient.




void main(void) {
    vec2 ts = 1.0 / uResolution;
    float l  = dot(texture2D(uTex, vUV).rgb,             vec3(0.299, 0.587, 0.114));
    float lx = dot(texture2D(uTex, vUV + vec2(ts.x, 0)).rgb, vec3(0.299, 0.587, 0.114));
    float ly = dot(texture2D(uTex, vUV + vec2(0, ts.y)).rgb, vec3(0.299, 0.587, 0.114));
    vec3 n = normalize(vec3(l - lx, l - ly, 0.5));
    vec3 ld = normalize(vec3(sin(uTime * 0.4), cos(uTime * 0.4), 0.6));
    float diff = max(dot(n, ld), 0.0);
    vec3 c = texture2D(uTex, vUV).rgb;
    gl_FragColor = vec4(c * (0.65 + 0.85 * diff), 1.0);
}
