#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.frag"

// librw's simple.frag for the particles that fade in where they meet what's behind them (soft particles).
// tex1 is the scene's distance in its red, rw::vk::sceneDistance: the camera's viewport, top row first

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in float v_fog;
layout(location = 3) in vec3 v_clip;
layout(location = 4) in vec3 v_view;
layout(location = 5) in float v_softDepth;

void
main(void)
{
	vec4 color = v_color*texture(tex0, TEXCOORD(v_tex0));
	if(v_softDepth > 0.0){
		vec2 ndc = v_clip.xy/v_clip.z;
		ivec2 size = textureSize(tex1, 0);
		ivec2 px = clamp(ivec2((vec2(ndc.x, -ndc.y)*0.5 + 0.5)*vec2(size)), ivec2(0), size - 1);
		float behind = texelFetch(tex1, px, 0).r;
		color.a *= clamp((behind - length(v_view))/v_softDepth, 0.0, 1.0);
	}
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	DoAlphaTest(color.a);
	fragColor = color;
}
