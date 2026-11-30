#version 450
// SDL's VULKAN_PixelShader_Colors.hlsl as GLSL that xost compiles.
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

layout(location = 1) in vec4 input_color;
layout(location = 0) out vec4 output_color;

void main()
{
    output_color = vec4(vec3(constants.color_scale), 1.0) * input_color;
}
