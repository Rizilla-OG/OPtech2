#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: tool UI triangles (Dear ImGui's vertices): pixel positions, uv, an RGBA8 colour

layout(push_constant) uniform PushConstant
{
	vec2 pixelToClip; // 2 / screen width, 2 / screen height
} pc;

layout(location = 0) in vec2 inVertex;
layout(location = 1) in vec2 inTexCoord;
layout(location = 2) in vec4 inColor;

layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec4 color;
layout(location = 2) out float aTreshold;

out gl_PerVertex {
	vec4 gl_Position;
};

void main() {
	gl_Position = vec4(inVertex * pc.pixelToClip - vec2(1.0), 0.0, 1.0);
	texCoord = inTexCoord;
	color = inColor;
	aTreshold = 0.0; // every fragment counts: the UI is blended
}
