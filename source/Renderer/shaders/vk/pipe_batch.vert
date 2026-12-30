#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
// pipe.vert's opaque draws without specular light or wind, env mapped as PIPE_ENV_NORMAL at most, batched: the world matrix, material and
// lights are the draw's record (rw::vk::batchAtomic). CAR: the vehicles', also env mapped as PIPE_ENV_NORMAL_XFORM and
// PIPE_ENV_UV1_BLEND and with specular light (rw::vk::batchMesh). DEPTH: only what pipe_batch_depth.frag needs
#include "pipe.glsl"
#include "header.vert"

layout(location = ATTRIB_POS) in vec3 in_pos;

layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_tex0;
#ifdef DEPTH
// the texture's and the sampler's slots
layout(location = 2) flat out uvec2 v_slots;
#else
#ifdef CAR
layout(location = 2) out vec3 v_tex1;
layout(location = 3) out vec3 v_spec;
#else
layout(location = 2) out vec2 v_tex1;
#endif
layout(location = 4) out float v_fog;
// the texture's, the samplers' (the env map's <<16) and the env map's slots, BATCH_* flags
layout(location = 7) flat out uvec4 v_texture;
layout(location = 8) flat out vec4 v_envFactor;
#endif

// keep in sync with librw's vkstate.cpp
struct BatchDraw
{
	mat4 world;	// CAR: the last row is the env map's scale and offset
	vec4 matColor;
	vec4 surfProps;	// ambient, diffuse in z. CAR: the specular light and its power in y and w
	uvec4 slots;	// light set (BATCH_* flags <<24), texture, samplers, env map
	vec4 envFactor;	// rgb, a: 1 the lit colour's. 0 no env map
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer BatchDraws
{
	BatchDraw d[];
};
struct BatchLights
{
	vec4 ambLight;
	vec4 params[MAX_LIGHTS];
	vec4 position[MAX_LIGHTS];
	vec4 direction[MAX_LIGHTS];
	vec4 color[MAX_LIGHTS];
};
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer BatchLightSets
{
	BatchLights l[];
};

#ifdef DEPTH
void
main(void)
{
	BatchDraw d = BatchDraws(u_batchAddr.xy).d[gl_InstanceIndex];
	v_tex0 = in_tex0;
	v_color = in_color * d.matColor;
	v_slots = d.slots.yz;
	gl_Position = ToVulkanClip(u_proj * u_view * (d.world * vec4(in_pos, 1.0)));
}
#else
// header.vert's DoDynamicLight with all the lights
vec3
BatchLight(BatchLightSets sets, uint s, vec3 V, vec3 N)
{
	float nlen = length(N);
	if(nlen > 0.0)
		N /= nlen;
	vec3 color = vec3(0.0);
	for(int i = 0; i < MAX_LIGHTS; i++){
		vec4 params = sets.l[s].params[i];
		if(params.x == 0.0)
			break;
		if(params.x == 1.0){
			float l = max(0.0, dot(N, -sets.l[s].direction[i].xyz));
			color += l*sets.l[s].color[i].rgb;
		}else if(params.x == 2.0){
			vec3 dir = V - sets.l[s].position[i].xyz;
			float dist = length(dir);
			float atten = max(0.0, (1.0 - dist/params.y));
			float l = max(0.0, dot(N, -normalize(dir)));
			color += l*sets.l[s].color[i].rgb*atten;
		}else if(params.x == 3.0){
			vec3 dir = V - sets.l[s].position[i].xyz;
			float dist = length(dir);
			float atten = max(0.0, (1.0 - dist/params.y));
			dir /= dist;
			float l = max(0.0, dot(N, -dir));
			float pcos = dot(dir, sets.l[s].direction[i].xyz);
			float ccos = -params.z;
			float falloff = (pcos-ccos)/(1.0-ccos);
			if(falloff < 0.0)
				l = 0.0;
			l *= max(falloff, params.w);
			return l*sets.l[s].color[i].rgb*atten;
		}
	}
	return color;
}

void
main(void)
{
	BatchDraw d = BatchDraws(u_batchAddr.xy).d[gl_InstanceIndex];
	BatchLightSets sets = BatchLightSets(u_batchAddr.zw);
	uint s = d.slots.x & 0xFFFFFFu;
	mat4 world = d.world;
#ifdef CAR
	vec4 envXform = vec4(world[0].w, world[1].w, world[2].w, world[3].w);
	world[0].w = world[1].w = world[2].w = 0.0;
	world[3].w = 1.0;
#endif
	// precise as pipe.vert's, the unbatched draws of the same geometry get the same depth
	precise vec4 Vertex = world * vec4(in_pos, 1.0);
	gl_Position = u_proj * u_view * Vertex;
	precise vec3 Normal = mat3(world) * in_normal;
	v_tex0 = in_tex0;
	v_color = in_color;
	v_color.rgb += sets.l[s].ambLight.rgb * d.surfProps.x;
	v_color.rgb += BatchLight(sets, s, Vertex.xyz, Normal) * d.surfProps.z;
#ifdef CAR
	v_spec = vec3(0.0);
	if(d.surfProps.y > 0.0){
		// as pipe.vert's
		vec3 N = normalize(Normal);
		vec3 L = -u_pipeSpecDir.xyz;
		vec3 E = -vec3(u_pipeCamNormal[0][2], u_pipeCamNormal[1][2], u_pipeCamNormal[2][2]);
		v_color.rgb += 0.25 * max(dot(N, L), 0.0) * d.surfProps.z;
		v_color.rgb += 0.75 * sets.l[s].ambLight.rgb * d.surfProps.x;
		float sp = max(dot(N, normalize(L + E)), 0.0);
		if(dot(N, L) > 0.0)
			v_spec = vec3(0.65 * d.surfProps.y * pow(sp, max(d.surfProps.w, 1.0)));
	}
#endif
	v_color = clamp(v_color, 0.0, 1.0);
	v_color *= d.matColor;
	v_texture = uvec4(d.slots.yzw, d.slots.x >> 24);
	v_envFactor = d.envFactor;
#ifdef CAR
	vec3 cn = (u_pipeCamNormal * vec4(Normal, 0.0)).xyz;
	uint mode = d.slots.x >> 25;
	if(mode == 2u)
		v_tex1 = vec3(cn.x * envXform.x + cn.z * envXform.z, cn.y * envXform.y + cn.z * envXform.w, cn.z);
	else if(mode == 3u)
		v_tex1 = vec3(in_tex1 + envXform.zw, 1.0);
	else
		v_tex1 = vec3(cn.xy, 1.0);
#else
	v_tex1 = (u_pipeCamNormal * vec4(Normal, 0.0)).xy;
#endif
	v_fog = DoFog(gl_Position.w);
	gl_Position = ToVulkanClip(gl_Position);
}
#endif
