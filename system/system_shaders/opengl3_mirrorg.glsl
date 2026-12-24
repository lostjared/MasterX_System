#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform float uTime;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec2 centeredUV = (uv - 0.5) * 2.0;

    float radius = length(centeredUV);
    float mask = smoothstep(1.0, 0.9, radius);

    float angle = atan(centeredUV.y, centeredUV.x) + uTime * 0.3;
    float refractAmount = pow(1.0 - radius, 2.0) * 0.2;

    vec2 refractedUV = vec2(
        centeredUV.x + sin(angle) * refractAmount,
        centeredUV.y + cos(angle) * refractAmount
    );

    vec2 crystalUV = refractedUV * 0.5 + 0.5;
    vec4 texColorBall = texture2D(uTex, crystalUV);
    vec4 texColorBackground = texture2D(uTex, uv);

    gl_FragColor = mix(texColorBackground, texColorBall, mask);
}
