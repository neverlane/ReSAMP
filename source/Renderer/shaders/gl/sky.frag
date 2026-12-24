FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN float v_fog;
void main(void)
{
    vec4 color = v_color;
    color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
    // rounds up to the next 8-bit level as often as the colour is past the lower one, with a noise threshold per pixel
    float n = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    color.rgb = floor(color.rgb*255.0 + n)/255.0;
    FRAGCOLOR(color);
}
