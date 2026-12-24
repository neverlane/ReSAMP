#version 460
#extension GL_GOOGLE_include_directive : require
#ifdef RT
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#endif
#include "header.frag"
#include "../stochastic.glsl"
#ifdef RT
// librw's sets of the render state's pipeline layout
#define RT_REFLECT_SET 2
#define RT_TEXTURE_SET 3
#include "rtreflect.glsl"
#endif

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in float v_fog;
#ifdef RT
layout(location = 3) in vec3 v_worldPos;
layout(location = 4) in float v_layer;	// 1 on the second layer
#endif

#ifdef RT
// the ray traced reflections (RT, with water.vert): on the second layer, drawn over the main one, so they go over
// both, the water's look scaled down by the fresnel and the reflection added. one ray each, so there's no noise
// how much it reflects head on, and at most
const float WATER_F0 = 0.02;
const float WATER_STRENGTH = 0.9;
// optimisation: no ray where the fresnel is under this, it's mostly looking down on it. what's over it is scaled
// to start from nothing there, so there's no edge
const float WATER_MIN_FRESNEL = 0.03;
// it fades to the water's own look between these distances from the camera, further the reflected casters aren't
// all in the acceleration structure. keep under RtShadows.cpp's RT_REFLECT_RANGE
const float WATER_FADE_START = 120.0;
const float WATER_FADE_END = 200.0;
// the rays start this far over the surface, more further away where it's less precise
const float WATER_OFFSET = 0.02;
const float WATER_OFFSET_SCALE = 0.0005;
// the reflected ray is kept this far above the horizon, the ripples may point it down
const float WATER_MIN_ELEVATION = 0.01;
// the ripples: waves in the second layer's uv (0.04 a unit, it scrolls with the current), whole cycles in a uv unit
// so they don't jump when the shift wraps. their directions and counts, phases and slopes
const int WATER_WAVES = 4;
const vec2 WATER_WAVE_FREQ[WATER_WAVES] = vec2[](vec2(3.0, 2.0), vec2(-2.0, 5.0), vec2(7.0, -3.0), vec2(-4.0, -9.0));
const float WATER_WAVE_PHASE[WATER_WAVES] = float[](0.0, 1.7, 4.1, 2.9);
const float WATER_WAVE_SLOPE[WATER_WAVES] = float[](0.012, 0.01, 0.008, 0.006);
// a wave fades out from where a pixel is this much of its length wide to this, so it doesn't alias
const float WATER_WAVE_ALIAS_LOW = 0.2;
const float WATER_WAVE_ALIAS_HIGH = 0.5;

// the rippled surface's normal, footprint how much uv a pixel covers
vec3
RippleNormal(float footprint)
{
	vec2 slope = vec2(0.0);
	for(int i = 0; i < WATER_WAVES; i++){
		vec2 k = WATER_WAVE_FREQ[i];
		float fade = 1.0 - smoothstep(WATER_WAVE_ALIAS_LOW, WATER_WAVE_ALIAS_HIGH, footprint*length(k));
		float c = cos(6.2831853*dot(k, v_tex0) + WATER_WAVE_PHASE[i]);
		slope += normalize(k)*(WATER_WAVE_SLOPE[i]*fade*c);
	}
	return normalize(vec3(-slope, 1.0));
}

// the water's colour with the reflection over it, the alpha grows with it
vec4
WaterReflect(vec4 color, float footprint)
{
	vec3 camPos = -transpose(mat3(u_view)) * u_view[3].xyz;
	vec3 toPos = v_worldPos - camPos;
	float dist = length(toPos);
	vec3 V = toPos/dist;
	// from under it, it's as it was
	float near = 1.0 - smoothstep(WATER_FADE_START, WATER_FADE_END, dist);
	if(V.z >= 0.0 || near <= 0.0)
		return color;
	vec3 N = RippleNormal(footprint);
	float fresnel = WATER_F0 + (1.0 - WATER_F0)*pow(1.0 - clamp(-dot(V, N), 0.0, 1.0), 5.0);
	float k = WATER_STRENGTH*clamp((fresnel - WATER_MIN_FRESNEL)/(1.0 - WATER_MIN_FRESNEL), 0.0, 1.0)*near;
	if(k <= 0.0)
		return color;
	vec3 R = reflect(V, N);
	if(R.z < WATER_MIN_ELEVATION)
		R = normalize(vec3(R.xy, WATER_MIN_ELEVATION));
	vec3 refl = RtReflect(v_worldPos + vec3(0.0, 0.0, WATER_OFFSET + dist*WATER_OFFSET_SCALE), R, dist, 0xFFu);
	float a = color.a + k - color.a*k;
	color.rgb = (color.rgb*color.a*(1.0 - k) + refl*k)/a;
	color.a = a;
	return color;
}
#endif

// the water's stochastic sampling, 1.2 times as dense as skygfx extended's
void
main(void)
{
	vec4 color = v_color*StochasticTexture(tex0, v_tex0 * 1.2);
#ifdef RT
	// the alpha test is the texture's, not the reflection's
	float alpha = color.a;
	float footprint = max(length(dFdx(v_tex0)), length(dFdy(v_tex0)));
	if(v_layer > 0.5)
		color = WaterReflect(color, footprint);
#else
	float alpha = color.a;
#endif
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	DoAlphaTest(alpha);
	fragColor = color;
}
