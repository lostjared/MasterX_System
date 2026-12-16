#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D uTex;
uniform float uTime;
varying vec2 vUV;
void main() {
    vec2 p = vUV + 0.008 * vec2(sin(vUV.y * 18.0 + uTime), cos(vUV.x * 18.0 + uTime));
    gl_FragColor = texture2D(uTex, p);
}
