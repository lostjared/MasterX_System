#version 450
// Adapted from LostMasterPiece2 data/gfx/fold-water.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f (params.x * 0.2)

vec3 getRainbowColor(float position) {
    float r = sin(position + 0.0) * 0.5 + 0.5;
    float g = sin(position + 2.0) * 0.5 + 0.5;
    float b = sin(position + 4.0) * 0.5 + 0.5;
    return vec3(r, g, b);
}

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}


void effect() {
    float time_t = pingPong(time_f, 10.0) + 2.0;
    float wave = sin(tc.y * 10.0 + time_f) * 0.05;
    vec2 new_tc = vec2(tc.x + wave, tc.y);
    vec4 texColor = texture(textTexture, new_tc);

    float spiralPosX = tc.x * cos(time_f) - tc.y * sin(time_f);
    float spiralPosY = tc.x * sin(time_f) + tc.y * cos(time_f);

    float rainbowPos = sqrt(spiralPosX * spiralPosX + spiralPosY * spiralPosY) * 10.0 + time_f * 5.0;

    vec3 rainbowColor = getRainbowColor(sin(rainbowPos * time_t));

    color = sin(vec4(mix(texColor.rgb, rainbowColor, 0.5), texColor.a) * time_t);
    color.a = 1.0;
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
