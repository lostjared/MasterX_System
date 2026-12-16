/*
Adapted for MasterX from MXVK shaders/G/game_minimap_glow.glsl.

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

// Stylized minimap-style overlay: blue grade, grid lines, soft radial glow.




void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 blue = mix(vec3(0.02, 0.08, 0.18), vec3(0.45, 0.85, 1.2), lum);
    vec2 g = abs(fract(vUV * vec2(20.0, 12.0)) - 0.5);
    float grid = smoothstep(0.48, 0.5, max(g.x, g.y));
    float ping = 0.5 + 0.5 * sin(uTime * 2.0 - length(vUV - 0.5) * 18.0);
    blue += vec3(0.1, 0.3, 0.5) * grid;
    blue += vec3(0.1, 0.4, 0.6) * pow(ping, 4.0) * 0.4;
    gl_FragColor = vec4(blue, 1.0);
}
