#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec2 centeredUV = uv * 2.0 - 1.0;

    float speedFactor = sin(uTime * 0.5) * 0.5 + 0.5;
    float angle1 = uTime * (0.2 + speedFactor * 0.8);
    float angle2 = uTime * (0.2 + (1.0 - speedFactor) * 0.8);

    float angle = centeredUV.x >= 0.0 ? angle1 : angle2;

    mat2 rotation = mat2(cos(angle), -sin(angle), sin(angle), cos(angle));
    centeredUV = rotation * centeredUV;

    centeredUV = abs(centeredUV);
    vec2 mirroredUV = mod(centeredUV, 1.0);
    vec4 texColor = texture2D(uTex, mirroredUV);

    float pulse = 0.5 + 0.5 * sin(uTime * 3.0);
    vec3 pulsatingColor = vec3(
        0.5 + 0.5 * sin(uTime + uv.x * 10.0),
        0.5 + 0.5 * cos(uTime + uv.y * 10.0),
        0.5 + 0.5 * sin(uTime + (uv.x + uv.y) * 10.0)
    ) * pulse;

    gl_FragColor = vec4(texColor.rgb * 0.7 + pulsatingColor * 0.3, texColor.a);
}

