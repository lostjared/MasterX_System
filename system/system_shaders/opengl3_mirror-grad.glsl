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
    ivec3 int_color;
    ivec4 isource = ivec4(source * 255);
    for(int i = 0; i < 3; ++i) {
        int_color[i] = int(255 * icolor[i]);
        int_color[i] = int_color[i]^isource[i];
        if(int_color[i] > 255)
            int_color[i] = int_color[i]%255;
        icolor[i] = float(int_color[i])/255;
    }
    icolor.a = 1.0;
return icolor;
}

void main(void) {
		 vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    uv = uv - floor(uv);     
    vec2 warp = uv + vec2(
        sin(uv.y * 10.0 + uTime) * 0.1,
        sin(uv.x * 20.0 + uTime) * 0.1
    );
    vec3 colorShift = vec3(
        0.2 * sin(uTime * 0.2) + 0.8,
        0.4 * sin(uTime * 0.4 + 6.0) + 0.5,
        0.8 * sin(uTime * 0.6 + 4.0) + 0.5
    );
    float time_t = mod(uTime, 50);
    float feedback = rand(uv + uTime);
    vec2 feedbackUv = warp;
    vec4 texColor = texture2D(uTex, feedbackUv);
    vec3 finalColor = texColor.rgb + colorShift;
    gl_FragColor = sin(vec4(finalColor, texColor.a) * (uTime * 0.5));
    gl_FragColor.a = 1.0;
}
