/* Adapted for MasterX from MXVK shaders/R/rainbow_light_swirl.glsl. */
#ifdef GL_ES
precision mediump float;
#endif


varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    vec2 centeredCoord = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    float angle = atan(centeredCoord.y, centeredCoord.x) + uTime;
    float radius = length(centeredCoord);
    float spiral = sin(10.0 * angle - 3.0 * uTime) * exp(-3.0 * radius);
    vec3 lightColor = vec3(0.1, 0.5, 0.8) * 0.5 * (1.0 + spiral);
    lightColor = sin(lightColor * uTime);
    vec4 texColor = texture2D(uTex, vUV);

    vec2 uv = vUV * 2.0 - 1.0;
    uv.y *= uResolution.y / uResolution.x;
    float t = mod(uTime, 15.0);
    float wave = sin(uv.x * 10.0 + t * 2.0) * 0.1;
    float expand = 0.5 + 0.5 * sin(t * 2.0);
    vec2 spiral_uv = uv * expand + vec2(cos(t), sin(t)) * 0.2;
    float new_angle = atan(spiral_uv.y + wave, spiral_uv.x) + t * 2.0;
    vec3 rainbow_color = rainbow(new_angle / (2.0 * 3.14159));
    vec3 blended_color = mix(texColor.rgb * lightColor, rainbow_color, 0.5);

    gl_FragColor= vec4(sin(blended_color * t), texColor.a);
}
