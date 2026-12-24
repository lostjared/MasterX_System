#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = vUV;
    vec2 center = vec2(0.5, 0.5);
    vec2 offset = uv - center;
    float dist = length(offset);

    float pulse = sin(dist * 30.0 - uTime * 10.0) * 0.1;
    vec2 pulseUV = uv + pulse * normalize(offset);
    float fractalFactor = cos(length(offset) * 15.0 + uTime * 5.0) * 0.2;
    vec2 fractalUV = pulseUV + fractalFactor * normalize(offset);
    vec2 explosionUV = fractalUV + dist * vec2(cos(uTime * 4.0), sin(uTime * 4.0)) * 0.2;
    vec3 rainbow = vec3(0.5 + 0.5 * sin(uTime + explosionUV.x * 10.0),
                        0.5 + 0.5 * sin(uTime + explosionUV.y * 10.0),
                        0.5 + 0.5 * sin(uTime * 2.0));
    float angle = atan(offset.y, offset.x) + sin(uTime * 3.0) * 2.0;
    vec2 swirlUV = center + dist * vec2(cos(angle), sin(angle)) * 1.5;

    vec2 combinedUV = mix(swirlUV, explosionUV, 0.7);
    vec4 texColor = texture2D(uTex, combinedUV);
    vec3 intenseColor = texColor.rgb * rainbow * 2.0;
    float glow = exp(-10.0 * dist) * 2.0;
    vec3 finalColor = mix(intenseColor, vec3(glow), 0.4);

    gl_FragColor = vec4(finalColor, texColor.a);
}

