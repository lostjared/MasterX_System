#version 130
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
const float PI = 3.1415926535897932384626433832795;

float pingPong(float x, float length){
    float m = mod(x, length*2.0);
    return m <= length ? m : length*2.0 - m;
}

void main(void){
    vec2 uv = vUV * 2.0 - 1.0;
    uv.x *= uResolution.x / uResolution.y;

    float radius = mix(0.8, 1.2, 0.5 + 0.5 * sin(uTime * 1.3));
    radius *= 2.0;

    float r = length(uv);
    float glow = 1.0 - smoothstep(radius - 0.25, radius, r);

    vec4 base = texture2D(uTex, vUV);

    vec3 pink = vec3(1.0, 0.2, 0.6);
    float pulse = 0.5 + 0.5 * sin(uTime * 3.0);
    vec3 aura = pink * glow * pulse * 1.5;

    vec3 blended = mix(base.rgb, aura + base.rgb * 0.6, glow);
    gl_FragColor = vec4(blended, base.a);
}
