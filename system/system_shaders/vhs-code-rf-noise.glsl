/*
Adapted for MasterX from MXVK shaders/V/vhs-code-rf-noise.glsl.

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

float hash21(vec2 p) {
    p = fract(p * vec2(5.3983, 5.4427));
    p += dot(p.yx, p.xy + vec2(21.5351, 14.3137));
    return fract(p.x * p.y * 95.4337);
}

void main(void) {
    vec2 uv = vUV;
    float frame = floor(uTime * 30.0);
    float line = floor(uv.y * max(uResolution.y, 1.0));
    float interference = sin(uv.y * 330.0 + uTime * 31.0);
    interference += 0.5 * sin(uv.y * 91.0 - uTime * 17.0);
    float burst = pow(hash21(vec2(floor(line * 0.125), floor(frame * 0.25))), 18.0);

    uv.x += interference * 0.0018 + burst * (hash21(vec2(line, frame)) - 0.5) * 0.18;
    uv = clamp(uv, 0.001, 0.999);

    vec3 image;
    image.r = texture2D(uTex, uv + vec2(0.0025, 0.0)).r;
    image.g = texture2D(uTex, uv).g;
    image.b = texture2D(uTex, uv - vec2(0.003, 0.0)).b;

    float fineSnow = hash21(gl_FragCoord.xy + frame * 47.0) - 0.5;
    float streakSnow = hash21(vec2(gl_FragCoord.x * 0.08 + frame, line)) - 0.5;
    float signalLoss = 0.04 + burst * 0.75;
    vec3 snow = vec3(fineSnow + streakSnow * 0.45);
    image = mix(image, vec3(0.5) + snow, signalLoss);
    image += interference * 0.012;
    image *= 0.95 + 0.05 * sin(line * 3.14159265);

    gl_FragColor = vec4(clamp(image, 0.0, 1.0), 1.0);
}
