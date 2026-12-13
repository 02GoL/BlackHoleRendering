struct VSOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
VSOutput vertexMain(uint id: SV_VertexID)
{
    VSOutput output;

    float2 positions[3] = {
        float2(-1, -1),
        float2(3, -1),
        float2(-1, 3)
    };

    float2 uvs[3] = {
        float2(0, 0),
        float2(2, 0),
        float2(0, 2)
    };

    output.position = float4(positions[id], 0, 1);
    output.uv = uvs[id];

    return output;
}

[[vk::binding(0, 0)]] Texture2D<float4> geodesicImage;
[[vk::binding(1, 0)]] SamplerState geodesicSampler;

[shader("fragment")]
float4 fragmentMain(VSOutput input) : SV_Target0
{
    return geodesicImage.Sample(geodesicSampler, input.uv);
}
