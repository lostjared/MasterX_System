/* Adapted for MasterX from MXVK shaders/C/crystal-3.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

void main(void) {
    float time_t = pingPong(uTime, 5.0) + 2.0;
    float radius = sin(0.5 * time_t);
    vec2 center = vec2(uResolution.x / 2.0, uResolution.y / 2.0);
    vec2 texCoord = vUV * uResolution;
    vec2 delta = texCoord - center;
    float dist = length(delta);
    float maxRadius = min(uResolution.x, uResolution.y) * radius;

    // Rotation logic
    float angle = uTime; // Rotate based on time
    float cosAngle = cos(angle);
    float sinAngle = sin(angle);
    vec2 rotatedDelta = vec2(
        cosAngle * delta.x - sinAngle * delta.y,
        sinAngle * delta.x + cosAngle * delta.y
    );

    vec2 newTexCoord = texCoord;

    if (dist < maxRadius) {
        float scaleFactor = 1.0 - sqrt(dist / maxRadius);
        newTexCoord = center + rotatedDelta * scaleFactor;
    }

    newTexCoord = clamp(newTexCoord / uResolution, 0.0, 1.0);
    vec4 texColor = texture2D(uTex, newTexCoord);
    
    gl_FragColor= texColor;
}
