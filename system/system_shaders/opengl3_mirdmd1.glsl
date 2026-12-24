#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec2 centeredUV = uv * 2.0 - 1.0;

    float speedFactorX = sin(uTime * 0.5) * 0.5 + 0.5;
    float speedFactorY = cos(uTime * 0.5) * 0.5 + 0.5;

    float angleX = uTime * (0.2 + speedFactorX * 0.8);
    float angleY = uTime * (0.2 + speedFactorY * 0.8);

    centeredUV.x = abs(centeredUV.x);
    centeredUV.y = abs(centeredUV.y);

    mat2 rotationX = mat2(cos(angleX), -sin(angleX), sin(angleX), cos(angleX));
    mat2 rotationY = mat2(cos(angleY), -sin(angleY), sin(angleY), cos(angleY));

    vec2 rotatedUV = centeredUV;
    rotatedUV.x = (rotationX * vec2(rotatedUV.x, 0.0)).x;
    rotatedUV.y = (rotationY * vec2(0.0, rotatedUV.y)).y;

    vec2 mirroredUV = mod(rotatedUV, 1.0);
    vec4 texColor = texture2D(uTex, mirroredUV);

    float pulse = 0.5 + 0.5 * sin(uTime * 3.0);
    vec3 pulsatingColor = vec3(
        0.5 + 0.5 * sin(uTime + uv.x * 10.0),
        0.5 + 0.5 * cos(uTime + uv.y * 10.0),
        0.5 + 0.5 * sin(uTime + (uv.x + uv.y) * 10.0)
    ) * pulse;

    gl_FragColor = vec4(texColor.rgb * 0.7 + pulsatingColor * 0.3, texColor.a);
}

