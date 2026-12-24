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

    if (centeredUV.x >= 0.0) {
        mat2 rotation1 = mat2(cos(angle1), -sin(angle1), sin(angle1), cos(angle1));
        centeredUV = rotation1 * centeredUV;
    } else {
        mat2 rotation2 = mat2(cos(angle2), -sin(angle2), sin(angle2), cos(angle2));
        centeredUV = rotation2 * centeredUV;
    }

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
    
    gl_FragColor = vec4(sin(gl_FragColor.rgb * uTime), texColor.a);
}

