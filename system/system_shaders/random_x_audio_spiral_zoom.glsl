/*
Adapted for MasterX from MXVK shaders/R/random_x_audio_spiral_zoom.glsl.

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
    float aspect = uResolution.x / uResolution.y;
    vec2 uv = (vUV - 0.5) * vec2(aspect, 1.0);
    float dist = length(uv);
    float angle = atan(uv.y, uv.x);

    // Bass drives logarithmic spiral zoom
    float zoomSpeed = 1.0 + 0.0 * 5.0;
    float spiralAngle = angle + log(dist + 0.01) * (3.0 + 0.0 * 4.0) - uTime * zoomSpeed;

    // RMS adds radial breathing
    float breathe = 1.0 + 0.0 * 0.4 * sin(uTime * 2.5);
    dist *= breathe;

    vec2 spiralUV = vec2(
        fract(spiralAngle / 6.28318 + 0.5),
        fract(log(dist + 0.01) * 2.0 + uTime * 0.5)
    );

    vec4 tex = texture2D(uTex, spiralUV);

    // Treble adds concentric ring emphasis
    float ring = sin(dist * (30.0 + 0.0 * 40.0) - uTime * 8.0);
    ring = smoothstep(0.8, 1.0, ring) * 0.0 * 0.4;
    tex.rgb += ring;

    // Center vignette inverts with peaks
    float vign = smoothstep(1.5, 0.2, dist);
    vign = mix(vign, 1.0, 0.0 * 0.5);
    tex.rgb *= vign;

    // Peak flash
    tex.rgb += smoothstep(0.7, 1.0, 0.0) * 0.2;

    gl_FragColor = vec4(clamp(tex.rgb, 0.0, 1.0), 1.0);
}
