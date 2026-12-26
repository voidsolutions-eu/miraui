// for motion.cpp: the new picture comes in from the left

parameter(float, progress, 0.0)

float4 effect_main(float2 uv, float2 pixel) { return uv.x < progress ? behind(uv) : before(uv); }
