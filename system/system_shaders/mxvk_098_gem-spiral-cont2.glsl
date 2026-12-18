/* Adapted for MasterX from MXVK shaders/G/gem-spiral-cont2.glsl. */
#ifdef GL_ES
precision mediump float;
#endif


varying vec2 vUV;

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;
uniform float alpha;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

// Neon Palette Generator
vec3 neonGradient(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (t + vec3(0.0, 0.33, 0.67)));
}

void main(void) {
    vec2 uv = (vUV * 2.0 - 1.0);
    float aspect = uResolution.x / uResolution.y;
    uv.x *= aspect;
    
    float d = length(uv);
    float lensStrength = 1.5; 
    
    vec3 normal = normalize(vec3(uv, 1.0 / lensStrength));
    
    float fisheyeRadius = atan(d, 1.0); 
    vec2 distortedUV = normalize(uv + 1e-6) * fisheyeRadius;

    float t = uTime * 0.8;
    
    float r_dist = length(distortedUV);
    float angle = atan(distortedUV.y, distortedUV.x);
    
    // Constant tightness modifier (e.g., 3.0). Adjust this to make the spiral tighter or looser.
    float spiral = angle + (log(r_dist + 0.1) * 3.0) - t * 1.5;
    
    float r = sin(spiral * 3.0 + t);
    float g = sin(spiral * 3.0 + t + 2.094);
    float b = sin(spiral * 3.0 + t + 4.188);
    
    vec3 spiralCol = vec3(r, g, b) * 0.5 + 0.5;
    
    vec3 lightDir = normalize(vec3(sin(uTime), cos(uTime), 1.0));
    float diff = max(dot(normal, lightDir), 0.0);
    float spec = pow(max(dot(reflect(-lightDir, normal), vec3(0,0,1)), 0.0), 16.0);
    
    vec3 texColor = texture2D(uTex, vUV).rgb;
    vec3 finalCol = mix(texColor, spiralCol * (diff + 0.5) + spec, 0.7);
    finalCol *= smoothstep(2.0, 0.5, d);
    
    gl_FragColor= vec4(finalCol * neonGradient(uTime), 1.0);
}
