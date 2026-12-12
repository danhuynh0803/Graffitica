[[vk::binding(0, 0)]]
cbuffer CameraData : register(b0)
{
    float4x4 view;
    float4x4 proj;
    float4x4 viewProj;
};

[[vk::push_constant]]
cbuffer ObjectRootConstants
{
    float4x4 model;
};

struct PSInput
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
};

[[vk::binding(0, 1)]]
Texture2D gTexture : register(t0);
[[vk::binding(1, 1)]]
SamplerState gSamplerLinear : register(s0);

[shader("vertex")]
PSInput VSMain(float4 position : POSITION, float3 normal : NORMAL, float2 uv : TEXCOORD)
{
    PSInput o;

    o.position = mul(model, float4(position.xyz, 1.0));
    o.position = mul(viewProj, o.position);
    //o.position = mul(float4(position.xyz, 1.0), model);
    //o.position = mul(o.position, viewProj);
    o.normal = normal;
    o.uv = uv;

    //o.position = float4(position.xyz, 1.0);
    return o;
}

[shader("fragment")]
float4 PSMain(PSInput input) : SV_TARGET
{
    //return float4(0.2, 0.8, 0.2, 1.0);
    
    float4 tex = gTexture.Sample(gSamplerLinear, input.uv);
    return tex;
}


//======================================================================================
//======================================================================================
//======================================================================================
//======================================================================================
// CPU compute part

struct VSInput
{
    float3 position;
    float4 color;
    float3 normal;
    float2 uv;
};

// Note: Slang does not support HLSL semantics for CPU compilation
struct VSOutput
{
    float4 position;
    float4 color;
    float3 normal;
    float2 uv;
};

VSOutput VertexImpl(VSInput input)
{
    VSOutput o;
    o.position = float4(input.position, 1.0);
    //o.color = input.color;
    // TODO
    //o.normal = input.normal;
    //o.uv = input.uv;

    return o;
}

float4 PixelImpl(VSOutput input)
{
    return float4(1,0,1,1); //input.color;
}

uniform StructuredBuffer<VSInput> RVertexInput;
uniform RWStructuredBuffer<VSOutput> RWVertexOutput;

[shader("compute")]
[numthreads(1,1,1)]
void cpu_VSMain(uint3 tid : SV_DispatchThreadID)
{
    //RWVertexOutput[tid.x] = VertexImpl(RVertexInput[tid.x]);
}

uniform StructuredBuffer<VSOutput> RPixelInput;
uniform RWStructuredBuffer<float4> RWPixelOutput;

[shader("compute")]
[numthreads(1,1,1)]
void cpu_PSMain(uint3 tid : SV_DispatchThreadID)
{
    //RWPixelOutput[tid.x] = PixelImpl(RPixelInput[tid.x]);
}
