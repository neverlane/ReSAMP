#version 450
#extension GL_EXT_samplerless_texture_functions : require
// the cached overlay, its colour already multiplied by its alpha
layout(set = 0, binding = 0) uniform texture2D u_overlay;
layout(location = 0) out vec4 fragColor;

void
main(void)
{
	fragColor = texelFetch(u_overlay, ivec2(gl_FragCoord.xy), 0);
}
