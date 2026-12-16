/*
Adapted for MasterX from MXVK shaders/N/neon_mouse.glsl.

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

uniform float value_alpha_r, value_alpha_g, value_alpha_b;


vec3 overlayBlend(vec3 base, vec3 blend, float opacity) {
    vec3 c2 = blend * 2.0;
    vec3 c1 = 1.0 - 2.0 * (1.0 - blend);
    vec3 result = mix(base * c2, c1, step(0.5, base));
    return mix(base, result, opacity);
}

void main(void) {
    vec2 ar = vec2(uResolution.x / uResolution.y, 1.0);
    vec2 m = (vec4(uResolution * 0.5, 0.0, 0.0).z > 0.5) ? (vec4(uResolution * 0.5, 0.0, 0.0).xy / uResolution) : vec2(0.5);
    vec2 uv = vUV;

    vec2 p = (uv - m) * ar;
    float dist = length(p);
    float angle = atan(p.y, p.x) + uTime * 5.0;
    float spiral = cos(10.0 * dist - angle);

    float ring = smoothstep(0.1, 0.2, abs(spiral) - dist * 0.5);
    float falloff = 1.0 - smoothstep(0.0, 0.6, dist);
    float mask = clamp(ring * falloff, 0.0, 1.0);

    vec3 neon = vec3(value_alpha_r, value_alpha_g, value_alpha_b);
    vec3 base = texture2D(uTex, uv).rgb;
    vec3 blended = overlayBlend(base, neon, mask);

    gl_FragColor = vec4(blended, 1.0);
}
