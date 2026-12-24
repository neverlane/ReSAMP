uniform sampler2D tex0;
FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN float v_fog;
void main(void)
{
    // the water's stochastic sampling, 1.2 times as dense as skygfx extended's
    vec4 color = v_color * StochasticTexture(tex0, v_tex0 * 1.2);
    color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
    DoAlphaTest(color.a);
    FRAGCOLOR(color);
}
