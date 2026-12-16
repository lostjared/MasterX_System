#ifdef GL_ES
precision mediump float;
#endif

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;
uniform float uStrength;
uniform vec3 uTint;
varying vec2 vUV;

void main() {
    vec4 image = texture2D(uTex, vUV);
    float aspect = uResolution.x / uResolution.y;
    float wave = cos((vUV.x * aspect + vUV.y * 0.35) * 9.0 - uTime * 1.8);
    float glow = smoothstep(0.2, 1.0, wave) * uStrength * 0.6;
    gl_FragColor = vec4(mix(image.rgb, uTint, glow), image.a);
}
