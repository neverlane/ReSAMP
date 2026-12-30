#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
// the batched buildings (pipe_batch.vert's DEPTH) into the small depth that the culling tests against
#include "header.frag"

// below it something may be seen through: the small mip levels have the holes' alpha mixed in
#define SOLID_ALPHA 0.9

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) flat in uvec2 v_slots;

// as pipe_batch.frag's
layout(set = 3, binding = 0) uniform texture2D u_batchTextures[];
layout(set = 3, binding = 1) uniform sampler u_batchSamplers[64];

void
main(void)
{
	float alpha = v_color.a;
	if(v_slots.x != 0xFFFFFFFFu)
		alpha *= texture(sampler2D(u_batchTextures[nonuniformEXT(v_slots.x)],
			u_batchSamplers[nonuniformEXT(v_slots.y & 0xFFFFu)]), TEXCOORD(v_tex0)).a;
	if(alpha < SOLID_ALPHA)
		discard;
	fragColor = vec4(1.0);
}
