/*
Adapted for MasterX from MXVK shaders/G/game_ant_fractal_ocean.glsl.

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

// Fractal ocean — soft blue tint with slow undulating wave bands.




void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV * 4.0;
    float w = sin(p.x + uTime * 0.4) * 0.5 + sin(p.y * 1.3 + uTime * 0.3) * 0.5;
    w = w * 0.5 + 0.5;
    vec3 ocean = mix(vec3(0.05, 0.25, 0.55), vec3(0.35, 0.75, 1.10), w);
    gl_FragColor = vec4(mix(c, c * ocean * 2.2, 0.50), 1.0);
}
