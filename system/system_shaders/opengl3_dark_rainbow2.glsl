#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float PI = 3.1415926535897932384626433832795;

float pingPong(float x, float length) {
    float m = mod(x, length * 2.0);
    return m <= length ? m : length * 2.0 - m;
}


vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float angle = atan(uv.y, uv.x) + pingPong(uTime  * PI, 5.0) * 20.0;

    vec3 rainbow_color = rainbow(angle / (2.0 * 3.14159));

    vec4 original_color = texture2D(uTex, vUV);
    vec3 blended_color = mix(original_color.rgb, rainbow_color, 0.5);

    gl_FragColor = vec4(sin(blended_color * uTime), original_color.a);
}
