#version 450

layout(location = 0) in vec2 out_uv;
layout(location = 0) out vec4 outColor;

layout(binding = 0) uniform sampler2D background_tex;
layout(binding = 6) uniform sampler2D text_mask;

layout(push_constant) uniform SpritePushConstants {
    float screenWidth;
    float screenHeight;
    float spritePosX;
    float spritePosY;
    float spriteSizeW;
    float spriteSizeH;
    float effectsOn;
    float padding2;
    vec4 params;
} pc;

void main() {
    vec2 screen_uv = gl_FragCoord.xy / vec2(pc.screenWidth, pc.screenHeight);
    vec4 background = texture(background_tex, screen_uv);
    float coverage = texture(text_mask, out_uv).a;
    outColor = vec4(background.rgb, background.a * coverage);
}
