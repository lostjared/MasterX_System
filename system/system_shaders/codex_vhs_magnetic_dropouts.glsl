/*
Adapted for MasterX from MXVK shaders/C/codex_vhs_magnetic_dropouts.glsl.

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
    return fract(sin(dot(p, vec2(19.19, 73.73))) * 45758.5453);
}

void main(void) {
    float t = uTime;
    vec2 uv = vUV;
    vec2 mouseUV = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.0) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / max(uResolution, vec2(1.0))) : vec2(0.5);
    float row = floor(uv.y * 160.0);
    float dropout = smoothstep(0.91, 1.0, hash(vec2(row, floor(t * 9.0))));
    float segment = smoothstep(0.2, 0.95, hash(vec2(floor(uv.x * 18.0), row)));
    float mask = dropout * segment;
    mask += smoothstep(1.0, 0.0, distance(vUV, mouseUV)) * 0.4;
    uv.x += mask * (hash(vec2(row, t)) - 0.5) * 0.07;
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    float gray = dot(c, vec3(0.299, 0.587, 0.114));
    c = mix(c, vec3(gray) * 1.25 + vec3(0.08), mask * 0.72);
    c += mask * vec3(hash(gl_FragCoord.xy + t * 100.0)) * 0.22;
    c *= 0.88 + 0.12 * sin(vUV.y * uResolution.y * 3.14159);
    gl_FragColor = vec4(c, 1.0);
}
