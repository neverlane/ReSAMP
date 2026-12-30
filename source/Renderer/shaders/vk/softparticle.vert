#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.vert"

// librw's im3d.vert for the soft particles, see softparticle.frag

layout(location = ATTRIB_POS)	in vec3 in_pos;

layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_tex0;
layout(location = 2) out float v_fog;
layout(location = 3) flat out float v_softScale;	// one over how deep it fades in, 0 for not at all

void
main(void)
{
	vec4 Vertex = u_world * vec4(in_pos, 1.0);
	vec4 View = u_view * Vertex;
	gl_Position = u_proj * View;
	v_color = in_color;
	v_tex0 = in_tex0;
	v_fog = DoFog(gl_Position.w);
	// the vertices' normal x is how deep it fades in
	v_softScale = in_normal.x > 0.0 ? 1.0/in_normal.x : 0.0;
	gl_Position = ToVulkanClip(gl_Position);
}
