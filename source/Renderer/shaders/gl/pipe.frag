uniform sampler2D tex0;
uniform sampler2D tex1;
uniform vec4 u_pipeEnv;
uniform vec4 u_pipeEnvFactor;
FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN vec3 v_tex1;
FSIN vec3 v_spec;
FSIN float v_fog;
void main(void)
{
#ifdef STOCHASTIC
    // skygfx extended samples it 1.2 times as dense
    vec4 color = v_color * StochasticTexture(tex0, v_tex0 * 1.2);
#else
    vec4 color = v_color * texture(tex0, vec2(v_tex0.x, 1.0 - v_tex0.y));
#endif
    int mode = int(u_pipeEnv.x);
    if (mode != 0) {
        vec2 uv = mode == 2 ? v_tex1.xy / v_tex1.z : v_tex1.xy;
        vec4 env = texture(tex1, vec2(uv.x, 1.0 - uv.y));
        if (mode == 3)
            color.rgb = mix(color.rgb, env.rgb, u_pipeEnvFactor.a);
        else
            color.rgb = clamp(color.rgb + env.rgb * (u_pipeEnv.y > 0.5 ? v_color.rgb : u_pipeEnvFactor.rgb), 0.0, 1.0);
    }
    color.rgb = clamp(color.rgb + v_spec, 0.0, 1.0);
    color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
    DoAlphaTest(color.a);
    FRAGCOLOR(color);
}
