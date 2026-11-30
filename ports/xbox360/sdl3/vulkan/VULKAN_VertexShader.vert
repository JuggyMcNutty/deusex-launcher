#version 450
// SDL's VULKAN_VertexShader.hlsl as GLSL that xost compiles: gl_PointSize in
// gl_PerVertex, where SDL's DXC-built SPIR-V has it apart (render/vulkan).
layout(push_constant) uniform VertexShaderConstants
{
    mat4 model;
    mat4 projectionAndView;
} pushConstants;

layout(location = 0) in vec2 input_pos;
layout(location = 1) in vec2 input_tex;
layout(location = 2) in vec4 input_color;

layout(location = 0) out vec2 output_tex;
layout(location = 1) out vec4 output_color;

out gl_PerVertex
{
    vec4 gl_Position;
    float gl_PointSize;
};

void main()
{
    vec4 pos = pushConstants.projectionAndView * (pushConstants.model * vec4(input_pos, 0.0, 1.0));
    // DXC's -fvk-invert-y, as SDL's shaders are built
    pos.y = -pos.y;
    gl_Position = pos;
    output_tex = input_tex;
    output_color = input_color;
    gl_PointSize = 1.0;
}
