/*
Adapted for MasterX from MXVK shaders/P/purple_haze.glsl.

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
    // Common parameters
    vec2 center = vec2(0.5);
    vec3 purpleTint = vec3(0.7, 0.0, 0.7); // Strong purple color

    // Wave 1: Diagonal Red Wave
    float ripple1 = sin(vUV.x * 12.0 + uTime * 5.0) * 0.03;
    ripple1 += sin(vUV.y * 9.6 + uTime * 6.0) * 0.03;
    vec2 tc1 = vUV + vec2(ripple1);
    tc1.y += sin(uTime * 2.5) * 0.02; // Vertical movement
    
    // Spiral effect
    vec2 pos1 = tc1 - center;
    float angle1 = length(pos1) * 8.0 + uTime * 3.0;
    mat2 rot1 = mat2(cos(angle1), -sin(angle1), sin(angle1), cos(angle1));
    tc1 = rot1 * pos1 + center;


    // Wave 2: Horizontal Blue Wave
    float ripple2 = sin(vUV.x * 15.0 + uTime * 6.5) * 0.025;
    ripple2 += sin(vUV.y * 4.5 + uTime * 4.5) * 0.025;
    vec2 tc2 = vUV + vec2(ripple2 * 1.5, -ripple2 * 0.7);
    tc2.y += sin(uTime * 3.0) * 0.015; // Vertical movement
    
    // Reverse spiral
    vec2 pos2 = tc2 - center;
    float angle2 = -length(pos2) * 6.0 + uTime * 2.5;
    mat2 rot2 = mat2(cos(angle2), -sin(angle2), sin(angle2), cos(angle2));
    tc2 = rot2 * pos2 + center;

    // Wave 3: Vertical Combined Wave
    float ripple3 = sin(vUV.x * 6.0 + uTime * 4.0) * 0.035;
    ripple3 += sin(vUV.y * 14.0 + uTime * 5.2) * 0.035;
    vec2 tc3 = vUV + vec2(ripple3 * 0.4, ripple3);
    tc3.y += sin(uTime * 4.5) * 0.025; // Vertical movement
    
    // Swirling spiral
    vec2 pos3 = tc3 - center;
    float angle3 = length(pos3) * 10.0 + uTime * 4.0;
    mat2 rot3 = mat2(cos(angle3), -sin(angle3), sin(angle3), cos(angle3));
    tc3 = rot3 * pos3 + center;

    // Sample texture with psychedelic combination
    vec3 c = vec3(0.0);
    c.r += texture2D(uTex, tc1).r * 1.2;
    c.b += texture2D(uTex, tc2).b * 1.2;
    c.rb += texture2D(uTex, tc3).rb * 0.8;

    // Apply purple tint and boost intensity
    gl_FragColor = vec4(c * purpleTint * 1.5, 1.0);
    gl_FragColor = mix(gl_FragColor, texture2D(uTex, vUV), 0.5);
    gl_FragColor = vec4(gl_FragColor.rgb, texture2D(uTex, vUV).a);
}
