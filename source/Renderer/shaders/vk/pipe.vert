#version 450
#extension GL_GOOGLE_include_directive : require
// vulkan version of gl/pipe.vert
#include "pipe.glsl"
#include "header.vert"

layout(location = ATTRIB_POS) in vec3 in_pos;

layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_tex0;
layout(location = 2) out vec3 v_tex1;
layout(location = 3) out vec3 v_spec;
layout(location = 4) out float v_fog;
// for the screen space reflections
layout(location = 5) out vec3 v_worldPos;
layout(location = 6) out vec3 v_worldNormal;

#ifdef WIND
// the noise repeats every WIND_PERIOD units, so the cpu keeps its offsets small (CustomPipeRender)
#define WIND_PERIOD 256.0

// a hash without sin, whose precision goes with big arguments
float
WindHash(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float
WindNoise(vec2 x)
{
	vec2 p = floor(x);
	vec2 f = fract(x);
	f = f * f * (3.0 - 2.0 * f);
	float a = WindHash(mod(p, WIND_PERIOD));
	float b = WindHash(mod(p + vec2(1.0, 0.0), WIND_PERIOD));
	float c = WindHash(mod(p + vec2(0.0, 1.0), WIND_PERIOD));
	float d = WindHash(mod(p + vec2(1.0, 1.0), WIND_PERIOD));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec3
WindSway(vec3 pos, float mask)
{
	// still vertices (the trunk, a far atomic's strength 0) skip the noise
	float strength = u_pipeWind.z * mask;
	if(strength > 0.0){
		float sway = (WindNoise(u_pipeWind.xy + pos.xy) - 0.5) * strength;
		pos += vec3(sway, sway, sway * 0.3);
	}
	return pos;
}
#endif

void
main(void)
{
	vec3 pos = in_pos;
	vec4 color = in_color;
#ifdef WIND
	// skygfx extended's sway: the day vertex alpha is the mask (0 sways the most), not an alpha
	float mask = 1.0 - color.a;
	pos = WindSway(pos, mask);
	color.a = 1.0;
#endif
	// precise: a curved triangle's neighbour (pipe.tesc) gets the same points in another pipeline
	precise vec4 Vertex = u_world * vec4(pos, 1.0);
	gl_Position = u_proj * u_view * Vertex;
	precise vec3 Normal = mat3(u_world) * in_normal;
	v_worldPos = Vertex.xyz;
	v_worldNormal = Normal;
	v_tex0 = in_tex0;
	v_color = color;
	v_color.rgb += u_ambLight.rgb * surfAmbient;
	v_color.rgb += DoDynamicLight(Vertex.xyz, Normal) * surfDiffuse;
	v_spec = vec3(0.0);
	if(u_pipeSpec.x > 0.0){
		// the original's specular light: diffuse 0.25, ambient 0.75, specular 0.65, non-local viewer
		vec3 N = normalize(Normal);
		vec3 L = -u_pipeSpecDir.xyz;
		vec3 E = -vec3(u_pipeCamNormal[0][2], u_pipeCamNormal[1][2], u_pipeCamNormal[2][2]);
		v_color.rgb += 0.25 * max(dot(N, L), 0.0) * surfDiffuse;
		v_color.rgb += 0.75 * u_ambLight.rgb * surfAmbient;
		float s = max(dot(N, normalize(L + E)), 0.0);
		if(dot(N, L) > 0.0)
			v_spec = vec3(0.65 * u_pipeSpec.x * pow(s, max(u_pipeSpec.y, 1.0)));
	}
	v_color = clamp(v_color, 0.0, 1.0);
	v_color *= u_matColor;
	int mode = int(u_pipeEnv.x);
	vec3 cn = (u_pipeCamNormal * vec4(Normal, 0.0)).xyz;
	if(mode == 2)
		v_tex1 = vec3(cn.x * u_pipeEnvXform.x + cn.z * u_pipeEnvXform.z, cn.y * u_pipeEnvXform.y + cn.z * u_pipeEnvXform.w, cn.z);
	else if(mode == 3)
		v_tex1 = vec3(in_tex1 + u_pipeEnvXform.zw, 1.0);
	else
		v_tex1 = vec3(cn.xy, 1.0);
	v_fog = DoFog(gl_Position.w);
	gl_Position = ToVulkanClip(gl_Position);
}
