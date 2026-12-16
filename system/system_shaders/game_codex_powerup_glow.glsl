/*
Adapted for MasterX from MXVK shaders/G/game_codex_powerup_glow.glsl.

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

// Powerup glow: bright radial bloom with rotating color cycle.




void main(void) {
    vec2 p = vUV - 0.5;
    vec3 c = texture2D(uTex, vUV).rgb;
    float glow = pow(max(0.0, 1.0 - length(p) * 1.8), 2.0);
    vec3 tint = 0.55 + 0.45 * cos(vec3(0.0, 2.1, 4.2) + uTime * 2.0);
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec3 bloom = texture2D(uTex, vUV + vec2(px.x * 3.0, 0)).rgb + texture2D(uTex, vUV - vec2(px.x * 3.0, 0)).rgb;
    bloom += texture2D(uTex, vUV + vec2(0, px.y * 3.0)).rgb + texture2D(uTex, vUV - vec2(0, px.y * 3.0)).rgb;
    c = c * 0.8 + bloom * 0.08 + tint * glow * 0.45;
    gl_FragColor = vec4(c, 1.0);
}
