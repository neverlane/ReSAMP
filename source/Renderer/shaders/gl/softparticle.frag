// librw's simple.frag for the particles that fade in where they meet what's behind them (soft particles).
// tex1 is the scene's depth, rw::gl3::sceneDepth: the camera's viewport, bottom row first
uniform sampler2D tex0;
uniform sampler2D tex1;
FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN float v_fog;
FSIN vec3 v_clip;
FSIN vec3 v_view;
FSIN float v_softDepth;
FSIN vec2 v_depthToView;
void main(void)
{
    vec4 color = v_color * texture(tex0, vec2(v_tex0.x, 1.0 - v_tex0.y));
    if (v_softDepth > 0.0)
    {
        vec2 ndc = v_clip.xy / v_clip.z;
        ivec2 size = textureSize(tex1, 0);
        ivec2 px = clamp(ivec2((ndc * 0.5 + 0.5) * vec2(size)), ivec2(0), size - 1);
        float depth = texelFetch(tex1, px, 0).r;
        // the view's z behind, from the depth's ndc z: z = B / (ndcZ - A)
        float behindZ = v_depthToView.y / (depth * 2.0 - 1.0 - v_depthToView.x);
        // along the particle's ray, as far as the scene behind it is past it
        float dist = length(v_view);
        color.a *= clamp(dist * (behindZ / v_view.z - 1.0) / v_softDepth, 0.0, 1.0);
    }
    color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
    DoAlphaTest(color.a);
    FRAGCOLOR(color);
}
