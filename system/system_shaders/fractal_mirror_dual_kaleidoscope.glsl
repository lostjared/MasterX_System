/*
Adapted for MasterX from MXVK shaders/F/fractal_mirror_dual_kaleidoscope.glsl.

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

const float TAU = 6.28318530718;

vec2 reflectUV(vec2 uv, float segments, vec2 c, float aspect) {
    vec2 p = uv - c;
    p.x *= aspect;
    float ang = atan(p.y, p.x);
    float rad = length(p);
    float step_ = TAU / segments;
    ang = mod(ang, step_);
    ang = abs(ang - step_ * 0.5);
    vec2 r = vec2(cos(ang), sin(ang)) * rad;
    r.x /= aspect;
    return r + c;
}

vec2 rotateUV(vec2 uv, float angle, vec2 c, float aspect) {
    float s = sin(angle), cc = cos(angle);
    vec2 p = uv - c;
    p.x *= aspect;
    p = mat2(cc, -s, s, cc) * p;
    p.x /= aspect;
    return p + c;
}

vec2 fractalFold(vec2 uv, float zoom, float t, vec2 c, float aspect, int iters) {
    vec2 p = uv;
    for (int i = 0; i < iters; i++) {
        p = abs((p - c) * (zoom + 0.15 * sin(t * 0.35 + float(i)))) - 0.5 + c;
        p = rotateUV(p, t * 0.12 + float(i) * 0.07, c, aspect);
    }
    return p;
}

void main(void) {
    float aLow = clamp(0.0, 0.0, 1.0);
    float aMid = clamp(0.0, 0.0, 1.0);
    float aHigh = clamp(0.0, 0.0, 1.0);
    float aPk = clamp(0.0, 0.0, 1.0);
    float t = uTime;
    float aspect = uResolution.x / uResolution.y;
    vec2 ctr = vec2(0.5);

    float seg1 = 6.0 + 2.0 * aLow;
    vec2 uv1 = reflectUV(vUV, seg1, ctr, aspect);
    float zoom = 1.4 + 0.4 * aMid;
    uv1 = fractalFold(uv1, zoom, t, ctr, aspect, 4);
    uv1 = 1.0 - abs(1.0 - 2.0 * fract(uv1));

    float seg2 = 8.0 + 2.0 * aHigh;
    vec2 uv2 = reflectUV(vUV, seg2, ctr, aspect);
    uv2 = fractalFold(uv2, zoom * 0.8, t * 0.7, ctr, aspect, 3);
    uv2 = 1.0 - abs(1.0 - 2.0 * fract(uv2));

    float dist = length((vUV - 0.5) * vec2(aspect, 1.0));
    float mixAmt = smoothstep(0.2, 0.6, dist) + 0.2 * sin(t * 2.0);
    mixAmt = clamp(mixAmt, 0.0, 1.0);

    vec4 t1 = texture2D(uTex, uv1);
    vec4 t2 = texture2D(uTex, uv2);
    vec4 tex = mix(t1, t2, mixAmt);

    tex.rgb *= 1.0 + aPk * 0.6;
    tex.rgb = mix(tex.rgb, tex.rgb * vec3(1.0 + aLow * 0.3, 1.0, 1.0 + aHigh * 0.25), aPk);
    gl_FragColor = tex;
}
