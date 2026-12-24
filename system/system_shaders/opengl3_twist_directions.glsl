#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform float uTime;

vec2 twist(vec2 coord, float twistAmount, float time, float direction) {
    float r = length(coord);
    float theta = atan(coord.y, coord.x);
    theta += (1.0 - r) * twistAmount * sin(time * direction);
    return vec2(cos(theta), sin(theta)) * r;
}

void main(void) {
    vec2 normCoord = gl_FragCoord.xy / uResolution.xy;

    vec2 centeredCoord = normCoord - vec2(0.5, 0.5);
    centeredCoord.x *= uResolution.x / uResolution.y;

    vec2 twistClockwise = twist(centeredCoord, 15.0, uTime, 1.0);

    vec2 twistCounterClockwise = twist(centeredCoord, 15.0, uTime, -1.0);

    twistClockwise.x *= uResolution.y / uResolution.x;
    twistCounterClockwise.x *= uResolution.y / uResolution.x;

    twistClockwise += vec2(0.5, 0.5);
    twistCounterClockwise += vec2(0.5, 0.5);
    vec4 texColorClockwise = texture2D(uTex, twistClockwise);
    vec4 texColorCounterClockwise = texture2D(uTex, twistCounterClockwise);

    gl_FragColor = mix(texColorClockwise, texColorCounterClockwise, 0.5);
}
