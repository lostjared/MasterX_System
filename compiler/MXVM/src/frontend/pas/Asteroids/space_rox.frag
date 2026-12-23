#version 450

layout(location = 0) in vec2 texCoord;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform SpriteConstants {
    layout(offset = 32) vec4 color;
} sprite;

void main() {
    float alpha = sprite.color.a;
    if (alpha < 0.0) {
        float glow = max(0.0, 1.0 - length(texCoord * 2.0 - 1.0));
        alpha = -alpha * glow;
    }
    outColor = vec4(sprite.color.rgb, alpha);
}
