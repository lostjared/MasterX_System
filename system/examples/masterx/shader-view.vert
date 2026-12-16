#ifdef GL_ES
precision mediump float;
#endif

attribute vec2 aPos;
attribute vec2 aUV;
uniform vec4 uProj;
uniform float uTime;
varying vec2 vUV;

void main() {
    gl_Position = vec4(aPos.x * uProj.x - 1.0,
                       aPos.y * uProj.y * uProj.w + uProj.z, 0.0, 1.0);
    float zoom = 0.97 + 0.03 * cos(uTime * 0.9);
    vUV = (aUV - 0.5) * zoom + 0.5;
}
