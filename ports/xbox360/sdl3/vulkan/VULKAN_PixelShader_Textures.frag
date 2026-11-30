#version 450
// SDL's VULKAN_PixelShader_Textures.hlsl as GLSL that xost compiles.
layout(set = 0, binding = 0) uniform Constants
{
    float scRGB_output;
    float texture_type;
    float input_type;
    float color_scale;
    vec4 texel_size;
    float tonemap_method;
    float tonemap_factor1;
    float tonemap_factor2;
    float sdr_white_point;
} constants;
layout(set = 0, binding = 1) uniform sampler2D texture0;

layout(location = 0) in vec2 input_tex;
layout(location = 1) in vec4 input_color;
layout(location = 0) out vec4 output_color;

void main()
{
    vec4 rgba = texture(texture0, input_tex);
    output_color = vec4(rgba.rgb * constants.color_scale, rgba.a) * input_color;
}
