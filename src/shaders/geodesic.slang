// geodesic.slang

static const int MAX_STEPS = 256;
static const float STEP_SIZE = 0.5;
static const float DISK_IN = 2.6;
static const float DISK_OUT = 12.0;

struct CameraUBO {
    float4x4 model;
    float4x4 view;
    float4x4 proj;
    float4 pos;
};

[[vk::binding(0, 0)]] ConstantBuffer<CameraUBO> camera;
[[vk::binding(0, 1)]] RWTexture2D<float4> outImage_;
[[vk::binding(0, 2)]] Texture2D<float4> panorama;
[[vk::binding(1, 2)]] SamplerState panoramaSampler;

struct PushConstants {
    float2 resolution;
    float deltaTime;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> pushConstants;

// Exact Schwarzschild null geodesic acceleration in Cartesian coordinates
float3 geodesicAccel(float3 pos, float h2, float rs)
{
    float r2 = dot(pos, pos);
    float r5 = r2 * r2 * sqrt(r2);
    return -1.5 * rs * h2 * pos / max(r5, 1e-8);
}

void rk4Step(inout float3 pos, inout float3 dir, float h2, float rs, float dt)
{
    float3 k1_p = dir;
    float3 k1_v = geodesicAccel(pos, h2, rs);

    float3 k2_p = dir + 0.5 * dt * k1_v;
    float3 k2_v = geodesicAccel(pos + 0.5 * dt * k1_p, h2, rs);

    float3 k3_p = dir + 0.5 * dt * k2_v;
    float3 k3_v = geodesicAccel(pos + 0.5 * dt * k2_p, h2, rs);

    float3 k4_p = dir + dt * k3_v;
    float3 k4_v = geodesicAccel(pos + dt * k3_p, h2, rs);

    pos += (dt / 6.0) * (k1_p + 2.0 * k2_p + 2.0 * k3_p + k4_p);
    dir += (dt / 6.0) * (k1_v + 2.0 * k2_v + 2.0 * k3_v + k4_v);
}

float4 shadeDisk(float3 hitPos, float diskIn, float diskOut) {
    float r = length(hitPos);
    float t = saturate((r - diskIn) / (diskOut - diskIn));

    float3 color = lerp(float3(1.0, 0.9, 0.7), float3(0.8, 0.25, 0.05), pow(t, 0.6));
    float alpha = smoothstep(0.0, 0.08, t) * (1.0 - smoothstep(0.6, 1.0, t));
    return float4(color * 1.4, alpha * 0.85);
}

float3 samplePanorama(float3 dir)
{
    dir = normalize(dir);
    float2 uv;
    uv.x = atan2(dir.z, dir.x) / (2.0 * 3.14159265) + 0.5;
    uv.y = acos(clamp(dir.y, -1.0, 1.0)) / 3.14159265;

    float3 col = panorama.SampleLevel(panoramaSampler, uv, 0).rgb;
    return pow(col, float3(2.2, 2.2, 2.2)); // Remove this line if using VK_FORMAT_*_SRGB
}

[shader("compute")]
[numthreads(16, 16, 1)]
void main(uint3 tid : SV_DispatchThreadID)
{
    if (tid.x >= pushConstants.resolution.x || tid.y >= pushConstants.resolution.y)
        return;

    float2 uv = (float2(tid.xy) + 0.5) / float2(pushConstants.resolution);
    float2 ndc = uv * 2.0 - 1.0;

    // camera.proj needs to be inverted
    float4 viewPosition = mul(camera.proj, float4(ndc, 1.0, 1.0));
    float3 viewDir = normalize(viewPosition.xyz / viewPosition.w);
    // camera.view needs to be inversed
    float3 dir = normalize(mul(camera.view, float4(viewDir, 0.0)).xyz);


    float3 pos = camera.pos.xyz;
    float rs = (camera.pos.w > 0.0) ? camera.pos.w : 1.0;

    float diskIn = DISK_IN * rs;
    float diskOut = DISK_OUT * rs;

    float3 h = cross(pos, dir);
    float h2 = dot(h, h);

    float3 accumColor = float3(0.0, 0.0, 0.0);
    float accumAlpha = 0.0;
    bool hitHorizon = false;

    for(int i = 0; i < MAX_STEPS; i++) {
        float3 prevPos = pos;

        float r = length(pos);
        float dt = STEP_SIZE * clamp(r * 0.25, 0.08 * rs, 2.5 * rs);

        rk4Step(pos, dir, h2, rs, dt);

        if(dot(pos, pos) <= rs * rs) {
            hitHorizon = true;
            break;
        }

        if(prevPos.y * pos.y < 0.0) {
            float fracCross = prevPos.y / (prevPos.y - pos.y);
            float3 hitPos = lerp(prevPos, pos, fracCross);
            float hitR = length(hitPos);

            if (hitR >= diskIn && hitR <= diskOut) {
                float4 disk = shadeDisk(hitPos, diskIn, diskOut);
                accumColor += (1.0 - accumAlpha) * disk.rgb * disk.a;
                accumAlpha += (1.0 - accumAlpha) * disk.a;

                if (accumAlpha > 0.99) break;
            }
        }

        if(r > 35.0 * rs && dot(pos, dir) > 0.0) {
            break;
        }
    }

    if (!hitHorizon) {
        accumColor += (1.0 - accumAlpha) * samplePanorama(dir);
    }

    accumColor = accumColor / (1.0 + accumColor);
    outImage_[tid.xy] = float4(pow(accumColor, float3(1.0 / 2.2)), 1.0);
}