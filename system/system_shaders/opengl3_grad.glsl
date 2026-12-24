#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

vec4 xor_RGB(vec4 icolor, vec4 source) {
    // Convert to integer RGB values (0-255)
    ivec3 int_color = ivec3(icolor.rgb * 255.0);
    ivec3 isource = ivec3(source.rgb * 255.0);

    // Perform XOR operation and ensure values stay within 0-255
    for (int i = 0; i < 3; ++i) {
        int_color[i] = (int_color[i] ^ isource[i]) % 256;
    }

    // Convert back to normalized float RGB
    vec3 result_color = vec3(int_color) / 255.0;

    // Ensure a minimum brightness to avoid black output
    result_color = max(result_color, vec3(0.1)); // Minimum brightness of 0.1 per channel

    return vec4(result_color, 1.0); // Preserve original alpha
}

void main(void) {

    if(uTime == 0.0) {
        gl_FragColor = vec4(1, 1, 1, 1);
        return;
    }

    vec2 uv = vUV;
    vec2 warp = uv + vec2(
        sin(uv.y * 10.0 + uTime) * 0.1,
        sin(uv.x * 10.0 + uTime) * 0.1
    );
    vec3 colorShift = vec3(
        0.5 * sin(uTime * 0.5) + 0.5,
        0.5 * sin(uTime * 0.7 + 2.0) + 0.5,
        0.5 * sin(uTime * 0.3 + 4.0) + 0.5
    );
    float feedback = rand(uv + uTime);
    vec2 feedbackUv = vUV;
    float time_t = mod(uTime, 50);
    vec4 texColor = texture2D(uTex, feedbackUv);
    vec3 finalColor = texColor.rgb + colorShift;
    gl_FragColor = vec4(finalColor, texColor.a);
    gl_FragColor = gl_FragColor * (0.5 + 0.5 * sin(texColor * time_t));
    gl_FragColor = xor_RGB(gl_FragColor, texColor);
    gl_FragColor.rgb = clamp(gl_FragColor.rgb, vec3(0.2), vec3(1.0));
    gl_FragColor.a = 1.0;
}
