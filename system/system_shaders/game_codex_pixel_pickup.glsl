/*
Adapted for MasterX from MXVK shaders/G/game_codex_pixel_pickup.glsl.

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

// Pixel pickup: temporary chunky sparkle overlay for collecting items.




float hash(vec2 p) { return fract(sin(dot(p, vec2(13.13, 171.7))) * 43758.5453); }

void main(void) {
    vec2 blocks = vec2(96.0, 54.0);
    vec2 b = floor(vUV * blocks);
    vec2 uv = (b + 0.5) / blocks;
    vec3 c = texture2D(uTex, uv).rgb;
    float sparkle = step(0.975, hash(b + floor(uTime * 18.0)));
    float pulse = 0.5 + 0.5 * sin(uTime * 8.0 + hash(b) * 6.283185);
    vec3 gold = vec3(1.0, 0.78, 0.18);
    c = mix(texture2D(uTex, vUV).rgb, c, 0.35);
    c += gold * sparkle * pulse;
    gl_FragColor = vec4(c, 1.0);
}
