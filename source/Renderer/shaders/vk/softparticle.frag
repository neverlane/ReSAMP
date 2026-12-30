#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.frag"

// librw's simple.frag for the particles that fade in where they meet what's behind them (soft particles).
// tex1 is the scene's depth along the view in its red, rw::vk::sceneDistance: the pixels of the camera's viewport, which
// starts at the image's corner. the smoke's drawn over itself many times, so it's as cheap as it gets

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in float v_fog;
layout(location = 3) flat in float v_softScale;

void
main(void)
{
	vec4 color = v_color*texture(tex0, TEXCOORD(v_tex0));
	DoAlphaTest(color.a);
	if(v_softScale > 0.0){
		float behind = texelFetch(tex1, ivec2(gl_FragCoord.xy), 0).r;
		color.a *= clamp((behind - 1.0/gl_FragCoord.w)*v_softScale, 0.0, 1.0);
	}
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	fragColor = color;
}
