/*
Adapted for MasterX from MXVK shaders/F/fractal_mirror_petal_reflect.glsl.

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

void main(void) {
    float aLow = clamp(0.0, 0.0, 1.0);
    float aMid = clamp(0.0, 0.0, 1.0);
    float aHigh = clamp(0.0, 0.0, 1.0);
    float aPk = clamp(0.0, 0.0, 1.0);
    float t = uTime;
    float aspect = uResolution.x / uResolution.y;
    vec2 ctr = vec2(0.5);

    vec2 p = (vUV - ctr) * vec2(aspect, 1.0);
    float rD = length(p);
    float ang = atan(p.y, p.x);

    float petals = 5.0 + 3.0 * aMid;
    float petalWave = 0.15 + 0.1 * aLow;
    float petalR = rD + petalWave * sin(ang * petals + t * 2.0);

    float seg = petals * 2.0;
    float step_ = TAU / seg;
    ang = mod(ang + t * 0.15, step_);
    ang = abs(ang - step_ * 0.5);

    vec2 petalUV = vec2(cos(ang), sin(ang)) * petalR;
    petalUV.x /= aspect;
    petalUV += ctr;
    petalUV = 1.0 - abs(1.0 - 2.0 * fract(petalUV));

    vec4 tex = texture2D(uTex, petalUV);
    tex.rgb *= 1.0 + aPk * 0.6;
    tex.rgb = mix(tex.rgb, tex.rgb * vec3(1.0 + aLow * 0.3, 1.0, 1.0 + aHigh * 0.25), aPk);
    gl_FragColor = tex;
}
