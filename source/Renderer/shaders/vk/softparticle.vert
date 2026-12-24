#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.vert"

// librw's im3d.vert for the soft particles, see softparticle.frag

layout(location = ATTRIB_POS)	in vec3 in_pos;

layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_tex0;
layout(location = 2) out float v_fog;
layout(location = 3) out vec3 v_clip;	// gl's clip space x, y and w
layout(location = 4) out vec3 v_view;	// relative to the camera
layout(location = 5) out float v_softDepth;

void
main(void)
{
	vec4 Vertex = u_world * vec4(in_pos, 1.0);
	vec4 View = u_view * Vertex;
	gl_Position = u_proj * View;
	v_color = in_color;
	v_tex0 = in_tex0;
	v_fog = DoFog(gl_Position.w);
	v_clip = gl_Position.xyw;
	v_view = View.xyz;
	// the vertices' normal x: how deep it fades in, 0 for not at all
	v_softDepth = in_normal.x;
	gl_Position = ToVulkanClip(gl_Position);
}
