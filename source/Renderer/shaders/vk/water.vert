#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.vert"

// librw's im3d.vert for the water's ray traced reflections (water.frag's RT): its world position, and its layer in
// the vertices' normal x (CWaterLevel's, 1 for the second)

layout(location = ATTRIB_POS)	in vec3 in_pos;

layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_tex0;
layout(location = 2) out float v_fog;
layout(location = 3) out vec3 v_worldPos;
layout(location = 4) out float v_layer;

void
main(void)
{
	vec4 Vertex = u_world * vec4(in_pos, 1.0);
	gl_Position = u_proj * u_view * Vertex;
	v_color = in_color;
	v_tex0 = in_tex0;
	v_fog = DoFog(gl_Position.w);
	v_worldPos = Vertex.xyz;
	v_layer = in_normal.x;
	gl_Position = ToVulkanClip(gl_Position);
}
