/* Adapted for MasterX from MXVK shaders/W/water_hq_17_liquid_mirror.glsl. */
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 vUV;

uniform sampler2D uTex;
uniform float uTime;

vec2 safeUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}

void main(void) {
    float horizon = 0.50 + sin(vUV.x * 4.0 + uTime * 0.25) * 0.012;
    float below = smoothstep(horizon - 0.01, horizon + 0.02, vUV.y);
    vec2 reflected = vec2(vUV.x, 2.0 * horizon - vUV.y);
    float ripple = sin(vUV.y * 48.0 + vUV.x * 11.0 - uTime * 2.2) * 0.009;
    ripple += sin(vUV.y * 83.0 - vUV.x * 17.0 + uTime * 1.6) * 0.003;
    reflected.x += ripple * below;
    vec2 uv = mix(vUV, reflected, below * 0.88);
    vec4 src = texture2D(uTex, safeUV(uv));
    float glint = pow(max(0.0, sin(vUV.y * 48.0 + vUV.x * 11.0 - uTime * 2.2)), 20.0) * below;
    vec3 rgb = mix(src.rgb, src.rgb * vec3(0.76, 0.91, 1.02), below * 0.25) + vec3(0.20) * glint;
    gl_FragColor= vec4(rgb, texture2D(uTex, vUV).a);
}
