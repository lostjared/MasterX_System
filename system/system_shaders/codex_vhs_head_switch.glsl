/*
Adapted for MasterX from MXVK shaders/C/codex_vhs_head_switch.glsl.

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

float hash(float n) {
    return fract(sin(n) * 9917.231);
}

void main(void) {
    float t = uTime;
    vec2 uv = vUV;
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    float switchZone = smoothstep(0.0, 0.10, uv.y) * (1.0 - smoothstep(0.18, 0.28, uv.y));
    float chatter = hash(floor(t * 24.0)) - 0.5;
    float mouseZone = smoothstep(1.0, 0.0, distance(vUV, mouseUV));
    uv.x += switchZone * (0.08 * chatter + 0.035 * sin(uv.y * 220.0 + t * 18.0));
    uv.y += switchZone * 0.018 * sin(uv.x * 90.0 + t * 9.0);
    uv.x += mouseZone * 0.04 * sin(uv.y * 180.0 + t * 14.0);
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    float whiteTear = switchZone * smoothstep(0.3, 1.0, hash(floor(uv.y * 120.0) + floor(t * 30.0)));
    c = mix(c, vec3(0.95), whiteTear * 0.35);
    c *= 0.82 + 0.18 * sin(vUV.y * uResolution.y * 3.14159);
    gl_FragColor = vec4(c, 1.0);
}
