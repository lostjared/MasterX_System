/* Adapted for MasterX from MXVK shaders/C/crystal.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    float radius = 0.5; // Example hardcoded radius
    vec2 center = vec2(uResolution.x / 2.0, uResolution.y / 2.0); // Hardcoded center to the middle of the screen

    vec2 texCoord = vUV * uResolution;
    vec2 delta = texCoord - center;
    float dist = length(delta);
    float maxRadius = min(uResolution.x, uResolution.y) * radius;

    vec2 newTexCoord = texCoord;

    if (dist < maxRadius) {
        float scaleFactor = 1.0 - sqrt(dist / maxRadius);
        newTexCoord = center + delta * scaleFactor;
    }

    newTexCoord = clamp(newTexCoord / uResolution, 0.0, 1.0);
    vec4 texColor = texture2D(uTex, newTexCoord);
    
    gl_FragColor= texColor;
}
