#version 450
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D art;
void main() {
    vec2 uv = tc * 2.0 - 1.0;
    float wave = sin(params.x + length(uv) * 20.0);
    uv *= 1.0 + 0.1 * (1.0 - params.w) * wave;
    color = vec4(texture(art, uv * 0.5 + 0.5).rgb * params.w, 1.0);
}
