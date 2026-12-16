/*
Adapted for MasterX from MXVK shaders/L/light_pulse.glsl.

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

void main(void) {
    float lightCycleSpeed = 2.0;
    float lightIntensity = 0.5 + (0.5 + 0.0 * 0.5) * sin(uTime * lightCycleSpeed);
    vec3 rainbow = vec3(
        sin(uTime + 0.0) * 0.5 + 0.5,
        sin(uTime + 2.094) * 0.5 + 0.5,
        sin(uTime + 4.188) * 0.5 + 0.5
    );

    vec4 rainbowLight = vec4(rainbow, 1.0) * lightIntensity;

    vec4 originalColor = texture2D(uTex, vUV);

    gl_FragColor = mix(originalColor, rainbowLight, 0.5 * lightIntensity);

    // --- Audio Reactivity: direct output modulation ---
    float _ab = clamp(0.0, 0.0, 1.0);
    float _abass = clamp(0.0, 0.0, 1.0);
    gl_FragColor.rgb *= 1.0 + _ab * 0.6;
    gl_FragColor.rgb = mix(gl_FragColor.rgb, gl_FragColor.rgb * vec3(1.0 + _abass * 0.3, 1.0 - _abass * 0.15, 1.0 + clamp(0.0, 0.0, 1.0) * 0.25), _ab);
    // --- End Audio Reactivity ---

}
