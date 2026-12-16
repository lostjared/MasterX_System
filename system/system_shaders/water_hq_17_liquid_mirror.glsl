/*
Adapted for MasterX from MXVK shaders/W/water_hq_17_liquid_mirror.glsl.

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

vec2 safeUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}

void main(void) {
    float horizon = 0.50 + sin(vUV.x * 4.0 + uTime * 0.25) * 0.012;
    float below = smoothstep(horizon - 0.01, horizon + 0.02, vUV.y);
    vec2 reflected = vec2(vUV.x, 2.0 * horizon - vUV.y);
    float ripple = sin(vUV.y * 48.0 + vUV.x * 11.0 - uTime * 2.2) * 0.009;
    ripple += sin(vUV.y * 83.0 - vUV.x * 17.0 + uTime * 1.6) * 0.003;
    reflected.x += ripple * below;
    vec2 uv = mix(vUV, reflected, below * 0.88);
    vec4 src = texture2D(uTex, safeUV(uv));
    float glint = pow(max(0.0, sin(vUV.y * 48.0 + vUV.x * 11.0 - uTime * 2.2)), 20.0) * below;
    vec3 rgb = mix(src.rgb, src.rgb * vec3(0.76, 0.91, 1.02), below * 0.25) + vec3(0.20) * glint;
    gl_FragColor = vec4(rgb, texture2D(uTex, vUV).a);
}
