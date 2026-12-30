#version 460
#extension GL_GOOGLE_include_directive : require
#ifdef RT
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#endif
// vulkan version of gl/pipe.frag
#include "pipe.glsl"
#include "header.frag"
#ifdef PIXEL_LIGHT
#include "lights.glsl"
#include "pipelight.glsl"
#endif
#ifdef STOCHASTIC
#include "../stochastic.glsl"
#endif
#ifdef RT
// librw's sets of the render state's pipeline layout
#define RT_REFLECT_SET 2
#define RT_TEXTURE_SET 3
#include "rtreflect.glsl"
#endif

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in vec3 v_tex1;
layout(location = 3) in vec3 v_spec;
layout(location = 4) in float v_fog;
layout(location = 5) in vec3 v_worldPos;
layout(location = 6) in vec3 v_worldNormal;
#ifdef PIXEL_LIGHT
layout(location = 7) in vec4 v_prelight;
#endif

// the screen space reflections (env mode 4, SSR): tex1 is the last frame's scene at half its size, tex2's levels the
// nearest and farthest depth along that camera's view (r, g) under each texel, the first at the copy's size
// (rw::vk::sceneCopy). the reflected ray is traced in the copy's pixels through the levels: a cell it passes all in
// front of or far behind is skipped whole and the next is a level up, the others are gone into a level down
layout(set = 1, binding = 2) uniform sampler2D tex2;
#ifdef SSR
// optimisation: the steps a ray may take, more the more it shows. most rays end in about 20, the few left are misses
const int SSR_MIN_ITERATIONS = 12;
const int SSR_MAX_ITERATIONS = 48;
const float SSR_FULL_ITERATIONS = 0.25;
// optimisation: a reflection fainter than this, or further than the fade, is the sky's, no ray is traced for it
const float SSR_MIN_TRACED = 0.02;
const float SSR_FADE_START = 50.0;
const float SSR_FADE_END = 80.0;
// how far behind what was seen the ray may be and still hit it: this, and this much of its depth
const float SSR_THICKNESS = 0.25;
const float SSR_THICKNESS_SCALE = 0.02;
// the rays end at this depth, short of the copy's sky (10000), or this close to the last frame's camera
const float SSR_FAR = 9000.0;
const float SSR_NEAR = 0.1;
// the ray starts this far off the surface, more further away
const float SSR_OFFSET = 0.02;
const float SSR_OFFSET_SCALE = 0.001;
// a step past a cell's edge, in the copy's pixels
const float SSR_NUDGE = 0.01;
// the hits fade out this close to the copy's edges, in uv
const float SSR_EDGE_FADE = 0.08;
// what reflects where the ray finds nothing: the sky's colours, darker below the horizon
const float SSR_GROUND_DARKEN = 0.4;
#endif
// texels with an alpha under 1 / this reflect less, the cut out ones not at all
const float SSR_ALPHA_CUTOUT = 10.0;

// the ray traced reflections (env mode 5, RT): u_pipeEnv z how strong, w the fresnel's head on reflectance.
// u_pipeRtFade xy the distances they fade out between, z 1 where the env map (as mode 1) takes over past them.
// the rays start this far off the surface, more further away where it's less precise
const float RT_OFFSET = 0.01;
const float RT_OFFSET_SCALE = 0.0005;
// the reflected ray is kept this far above the triangle, the smooth normal may point it in
const float RT_MIN_ELEVATION = 0.02;

#ifdef SSR
// the clip space point in the copy's pixels
vec2
SsrPixel(vec4 clip, vec2 size)
{
	// gl's ndc y is up, the copy's top row is first
	vec2 ndc = clip.xy / clip.w;
	return vec2(0.5 + 0.5*ndc.x, 0.5 - 0.5*ndc.y) * size;
}

vec3
SsrSky(vec3 R)
{
	vec3 sky = mix(u_pipeSkyBottom.rgb, u_pipeSkyTop.rgb, smoothstep(0.0, 0.6, R.z));
	return R.z < 0.0 ? sky * mix(1.0, SSR_GROUND_DARKEN, smoothstep(0.0, 0.3, -R.z)) : sky;
}

float
SsrEdgeFade(vec2 uv)
{
	vec2 e = min(uv, 1.0 - uv);
	return smoothstep(0.0, SSR_EDGE_FADE, min(e.x, e.y));
}

// the copy's colour at the pixel position, faded into the miss at its edges
vec3
SsrHit(vec2 px, vec2 size, vec3 miss)
{
	vec2 uv = px / size;
	return mix(miss, textureLod(tex1, uv, 0.0).rgb, SsrEdgeFade(uv));
}

// the reflection of the ray from P along R in up to maxSteps steps, N the surface's normal, miss where it finds nothing
vec3
SsrReflect(vec3 P, vec3 N, vec3 R, vec3 miss, int maxSteps)
{
	vec3 rel = P - u_pipeSsrCamPos.xyz;
	rel += N * (SSR_OFFSET + SSR_OFFSET_SCALE * length(rel));
	vec4 c0 = u_pipeSsrViewProj * vec4(rel, 1.0);
	vec4 cd = u_pipeSsrViewProj * vec4(R, 0.0);
	if(c0.w <= SSR_NEAR || c0.w >= SSR_FAR)
		return miss;
	// to the far depth going away from the camera, to the near one coming closer
	float tEnd = cd.w > 0.0 ? (SSR_FAR - c0.w)/cd.w : cd.w < 0.0 ? (SSR_NEAR - c0.w)/cd.w : SSR_FAR;
	ivec2 isize = textureSize(tex1, 0);
	vec2 size = vec2(isize);
	vec2 s0 = SsrPixel(c0, size);
	if(any(lessThan(s0, vec2(0.0))) || any(greaterThanEqual(s0, size)))
		return miss;
	vec2 d = SsrPixel(c0 + cd*tEnd, size) - s0;
	d = mix(d, vec2(1.0e-4), lessThan(abs(d), vec2(1.0e-4)));
	// 1 over the depth changes linearly along the ray in the copy's pixels
	float k0 = 1.0/c0.w;
	float dk = 1.0/(c0.w + cd.w*tEnd) - k0;
	// cut at the copy's edges, u goes from 0 to 1 over what's left
	vec2 uEdge = (mix(vec2(0.0), size, greaterThan(d, vec2(0.0))) - s0)/d;
	float cut = min(1.0, min(uEdge.x, uEdge.y));
	d *= cut;
	dk *= cut;
	float len = max(abs(d.x), abs(d.y));
	if(len < 1.0)
		return miss;
	vec2 invD = 1.0/d;
	vec2 dirStep = step(0.0, d);
	float nudge = SSR_NUDGE/len;
	int maxLevel = textureQueryLevels(tex2) - 1;
	// from past the start's own pixel
	vec2 ub0 = (floor(s0) + dirStep - s0)*invD;
	float u = min(ub0.x, ub0.y) + nudge;
	int level = 0;
	// the hits count once the ray's out in front of what was seen. a moving car's last surface, or the depth's
	// precision, can have it start behind the car's own
	bool clear = false;
	for(int i = 0; i < maxSteps && u < 1.0; i++){
		vec2 pos = s0 + d*u;
		float cellSize = float(1 << level);
		vec2 cell = floor(pos/cellSize);
		vec2 ub = ((cell + dirStep)*cellSize - s0)*invD;
		float uExit = min(min(ub.x, ub.y), 1.0);
		// the levels' last texels take the pixels left over
		ivec2 texel = clamp(ivec2(cell), ivec2(0), max(isize >> level, ivec2(1)) - 1);
		vec2 range = texelFetch(tex2, texel, level).rg;
		float kA = k0 + dk*u;
		float kB = k0 + dk*uExit;
		float kNear = 1.0/range.x;
		float kFar = 1.0/range.y;
		float kBehind = 1.0/(range.y*(1.0 + SSR_THICKNESS_SCALE) + SSR_THICKNESS);
		// in front of all of the cell or behind all of it and its thickness, still behind all of it before it's clear
		bool skip = clear ? min(kA, kB) > kNear || max(kA, kB) < kBehind : max(kA, kB) <= kFar;
		if(skip){
			u = uExit + nudge;
			level = min(level + 1, maxLevel);
			continue;
		}
		if(level > 0){
			// optimisation: the part before it can reach the cell's depths too
			if(dk != 0.0 && (clear || dk > 0.0))
				u = max(u, ((clear ? (dk < 0.0 ? kNear : kBehind) : kFar) - k0)/dk);
			level--;
			continue;
		}
		if(!clear){
			// out in front in this pixel, the hits start past it
			clear = true;
			u = uExit + nudge;
			continue;
		}
		// coming in front of the depth it hits where it reaches it
		float uHit = kA > kNear ? clamp((kNear - k0)/dk, u, uExit) : u;
		return SsrHit(s0 + d*uHit, size, miss);
	}
	// the sky it goes off to, if the copy saw it at the ray's far end
	if(u >= 1.0 && cut >= 1.0 && cd.w > 0.0){
		vec2 end = s0 + d;
		if(texelFetch(tex2, clamp(ivec2(end), ivec2(0), isize - 1), 0).r >= SSR_FAR)
			return SsrHit(end, size, miss);
	}
	return miss;
}
#endif

void
main(void)
{
	vec4 light = v_color;
	vec3 spec = v_spec;
#ifdef PIXEL_LIGHT
	// the curved triangles fade out to the vertices' light with their curve
	vec3 pixelLight = v_prelight.rgb;
	vec3 pixelSpec = PipeLight(pixelLight, v_worldPos, v_worldNormal);
	light.rgb = mix(light.rgb, clamp(pixelLight, 0.0, 1.0) * u_matColor.rgb, u_tessParams.z);
	spec = mix(spec, pixelSpec, u_tessParams.z);
#endif
#ifdef STOCHASTIC
	// skygfx extended samples it 1.2 times as dense
	vec4 color = light * StochasticTexture(tex0, v_tex0 * 1.2);
#else
	vec4 color = light * texture(tex0, TEXCOORD(v_tex0));
#endif
	float alpha = color.a;
	int mode = int(u_pipeEnv.x);
#ifdef SSR
	if(mode == 4){
		// optimisation: what the texture's alpha test discards traces nothing. nothing after it needs derivatives
		DoAlphaTest(alpha);
		// the camera's position from its view matrix, a rotation and the position turned by it
		vec3 camPos = -transpose(mat3(u_view)) * u_view[3].xyz;
		vec3 toPos = v_worldPos - camPos;
		float dist = length(toPos);
		vec3 V = toPos / dist;
		vec3 N = normalize(v_worldNormal);
		if(dot(N, V) > 0.0)
			N = -N;
		vec3 R = reflect(V, N);
		// schlick's fresnel, factor g is how much it reflects head on, r how strong it is at all
		float f0 = u_pipeEnvFactor.g;
		float fresnel = f0 + (1.0 - f0) * pow(1.0 - clamp(-dot(V, N), 0.0, 1.0), 5.0);
		// cut out texels (alpha near 0) don't reflect
		float k = clamp(fresnel * u_pipeEnvFactor.r, 0.0, 1.0) * clamp(color.a * SSR_ALPHA_CUTOUT, 0.0, 1.0);
		// optimisation: none of it would show in 8 bits
		if(k >= 1.0 / 255.0){
			vec3 refl = SsrSky(R);
			float near = 1.0 - smoothstep(SSR_FADE_START, SSR_FADE_END, dist);
			float traced = k * near;
			if(traced >= SSR_MIN_TRACED){
				int steps = int(mix(float(SSR_MIN_ITERATIONS), float(SSR_MAX_ITERATIONS), clamp(traced / SSR_FULL_ITERATIONS, 0.0, 1.0)));
				refl = mix(refl, SsrReflect(v_worldPos, N, R, refl, steps), near);
			}
			// over what's blended in front of it the reflection isn't seen through: the alpha grows with it
			float a = color.a + k - color.a * k;
			if(a > 0.0)
				color.rgb = (color.rgb * color.a * (1.0 - k) + refl * k) / a;
			color.a = a;
		}
	}
	else
#endif
#ifdef RT
	if(mode == 5){
		vec3 camPos = -transpose(mat3(u_view)) * u_view[3].xyz;
		vec3 toPos = v_worldPos - camPos;
		float dist = length(toPos);
		vec3 V = toPos / dist;
		vec3 N = normalize(v_worldNormal);
		if(dot(N, V) > 0.0)
			N = -N;
		// the triangle's own normal, towards the camera
		vec3 Ng = normalize(cross(dFdx(v_worldPos), dFdy(v_worldPos)));
		if(dot(Ng, V) > 0.0)
			Ng = -Ng;
		float near = 1.0 - smoothstep(u_pipeRtFade.x, u_pipeRtFade.y, dist);
		// the env map further away
		if(near < 1.0 && u_pipeRtFade.z > 0.5){
			vec4 env = texture(tex1, TEXCOORD(v_tex1.xy));
			color.rgb = clamp(color.rgb + env.rgb * (u_pipeEnv.y > 0.5 ? light.rgb : u_pipeEnvFactor.rgb) * (1.0 - near), 0.0, 1.0);
		}
		float f0 = u_pipeEnv.w;
		float fresnel = f0 + (1.0 - f0) * pow(1.0 - clamp(-dot(V, N), 0.0, 1.0), 5.0);
		float k = clamp(fresnel * u_pipeEnv.z, 0.0, 1.0) * clamp(color.a * SSR_ALPHA_CUTOUT, 0.0, 1.0) * near;
		if(k > 0.0){
			vec3 R = reflect(V, N);
			float above = dot(R, Ng);
			if(above < RT_MIN_ELEVATION)
				R = normalize(R + Ng * (RT_MIN_ELEVATION - above));
			vec3 refl = RtReflect(v_worldPos + Ng * (RT_OFFSET + dist * RT_OFFSET_SCALE), R, dist, 0xFFu);
			float a = color.a + k - color.a * k;
			if(a > 0.0)
				color.rgb = (color.rgb * color.a * (1.0 - k) + refl * k) / a;
			color.a = a;
		}
	}
	else
#endif
	if(mode != 0){
		vec2 uv = mode == 2 ? v_tex1.xy / v_tex1.z : v_tex1.xy;
		vec4 env = texture(tex1, TEXCOORD(uv));
		if(mode == 3)
			color.rgb = mix(color.rgb, env.rgb, u_pipeEnvFactor.a);
		else
			color.rgb = clamp(color.rgb + env.rgb * (u_pipeEnv.y > 0.5 ? light.rgb : u_pipeEnvFactor.rgb), 0.0, 1.0);
	}
	color.rgb = clamp(color.rgb + spec, 0.0, 1.0);
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	// the alpha test is the texture's, not the reflection's
	DoAlphaTest(alpha);
	fragColor = color;
}
