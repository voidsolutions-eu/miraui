// vertex shader of a triangle that covers everything, for halve.hlsl, soften.hlsl and clear.hlsl, and for an effect's shader that
// draws into its memory: it hands over what place.hlsl does. it needs no vertices

#define EFFECT_NONE
#include "effect.hlsli"

ps_input main(uint index : SV_VertexID)
{
    ps_input output;
    output.pos = float4(index == 1 ? 3.0 : -1.0, index == 2 ? 3.0 : -1.0, 0.0, 1.0);
    output.col = 1.0;
    output.uv = 0.0;
    return output;
}
