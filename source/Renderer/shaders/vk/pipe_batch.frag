#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
// pipe.frag's opaque draws without specular light, env mapped as PIPE_ENV_NORMAL at most, batched (pipe_batch.vert)
#include "pipe.glsl"
#include "header.frag"
#include "../stochastic.glsl"

// the records' flags, keep in sync with CustomPipelinesCommon.cpp
#define BATCH_STOCHASTIC 1u

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in vec2 v_tex1;
layout(location = 4) in float v_fog;
layout(location = 7) flat in uvec4 v_texture;
layout(location = 8) flat in vec4 v_envFactor;

// librw's set of the ray traced casters' textures, the batched draws' samplers next to them
layout(set = 3, binding = 0) uniform texture2D u_batchTextures[];
layout(set = 3, binding = 1) uniform sampler u_batchSamplers[64];

void
main(void)
{
	vec4 color = v_color;
	// no texture is white
	uint t = v_texture.x;
	uint s = v_texture.y & 0xFFFFu;
	if(t != 0xFFFFFFFFu && (v_texture.w & BATCH_STOCHASTIC) != 0u){
		// pipe.frag's StochasticTexture, a sampler made here can't be passed. skygfx extended samples it 1.2 times as dense
		vec2 uv = v_tex0 * 1.2;
		vec2 o0, o1, o2;
		vec3 w;
		StochasticGrid(uv, o0, o1, o2, w);
		vec2 dx = vec2(dFdx(uv).x, -dFdx(uv).y);
		vec2 dy = vec2(dFdy(uv).x, -dFdy(uv).y);
		color *= textureGrad(sampler2D(u_batchTextures[nonuniformEXT(t)], u_batchSamplers[nonuniformEXT(s)]),
				vec2(uv.x + o0.x, 1.0 - uv.y - o0.y), dx, dy) * w.x +
			textureGrad(sampler2D(u_batchTextures[nonuniformEXT(t)], u_batchSamplers[nonuniformEXT(s)]),
				vec2(uv.x + o1.x, 1.0 - uv.y - o1.y), dx, dy) * w.y +
			textureGrad(sampler2D(u_batchTextures[nonuniformEXT(t)], u_batchSamplers[nonuniformEXT(s)]),
				vec2(uv.x + o2.x, 1.0 - uv.y - o2.y), dx, dy) * w.z;
	}else if(t != 0xFFFFFFFFu)
		color *= texture(sampler2D(u_batchTextures[nonuniformEXT(t)], u_batchSamplers[nonuniformEXT(s)]), TEXCOORD(v_tex0));
	float alpha = color.a;
	if(v_envFactor != vec4(0.0)){
		vec4 env = vec4(1.0);
		if(v_texture.z != 0xFFFFFFFFu)
			env = texture(sampler2D(u_batchTextures[nonuniformEXT(v_texture.z)],
				u_batchSamplers[nonuniformEXT(v_texture.y >> 16)]), TEXCOORD(v_tex1));
		color.rgb = clamp(color.rgb + env.rgb * (v_envFactor.a > 0.5 ? v_color.rgb : v_envFactor.rgb), 0.0, 1.0);
	}
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	DoAlphaTest(alpha);
	fragColor = color;
}
