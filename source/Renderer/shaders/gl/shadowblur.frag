// vk/shadowblur.frag's
uniform sampler2D tex0;
uniform sampler2D tex1;
FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN float v_fog;
void main(void)
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec2 size = textureSize(tex0, 0) / 2;
    if (any(equal(p, ivec2(0))) || any(equal(p, size - 1)))
    {
        FRAGCOLOR(vec4(0.0, 0.0, 0.0, 1.0));
        return;
    }
    const float w[9] = float[](1.0, 8.0, 28.0, 56.0, 70.0, 56.0, 28.0, 8.0, 1.0);
    vec2 step = 2.0 / vec2(textureSize(tex0, 0));
    vec4 sum = vec4(0.0);
    for (int j = 0; j < 9; j++)
    {
        vec4 row = vec4(0.0);
        for (int i = 0; i < 9; i++)
        {
            vec2 uv = v_tex0 + vec2(i - 4, j - 4) * step;
            row += w[i] * texture(tex0, vec2(uv.x, 1.0 - uv.y));
        }
        sum += w[j] * row;
    }
    FRAGCOLOR(vec4((1.0 - sum.rgb / 65536.0) * texture(tex1, vec2(v_tex0.x, 1.0 - v_tex0.y)).rgb, 1.0));
}
