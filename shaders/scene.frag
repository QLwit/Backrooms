// scene.frag —— 场景片元着色器（独立文件，运行时读取编译）
// 纹理全部由哈希/值噪声/条纹/网格在运行时生成，不读取任何外部贴图。
#version 330 core

#define MAX_LIGHTS 32

struct Light {
    vec3  position;
    vec3  color;
    float intensity;
    float range;
};

in vec3  WorldPos;
in vec3  Normal;
in vec2  TexCoord;
in float Material;

uniform Light uLights[MAX_LIGHTS];
uniform int   uLightCount;
uniform vec3  uViewPos;
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uTime;

out vec4 FragColor;

// ---- 确定性哈希与 2D 值噪声（运行时生成纹理用）--------------------------
float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// 程序化基底纹理：按材质返回反照率颜色
vec3 albedo(float material)
{
    vec2 uv = TexCoord;

    if (material < 0.5)
    {
        // 0 地毯：暗黄褐色 + 细密网格纤维
        vec3 base = vec3(0.55, 0.47, 0.30);
        float grid = step(0.92, fract(uv.x * 2.0)) + step(0.92, fract(uv.y * 2.0));
        float fiber = noise(uv * 14.0) * 0.12;
        return base * (1.0 - 0.15 * grid) + fiber;
    }
    else if (material < 1.5)
    {
        // 1 墙纸：潮湿暗黄 + 竖条纹 + 局部污渍
        vec3 base = vec3(0.72, 0.66, 0.42);
        float stripe = 0.06 * sin(uv.x * 18.0);
        float stain  = smoothstep(0.55, 0.9, noise(uv * 3.0)) * 0.25;
        // 踢脚线（底部深色条带）
        float baseboard = smoothstep(0.55, 0.5, uv.y);
        vec3 col = base - stripe - stain;
        col = mix(col, vec3(0.30, 0.27, 0.18), baseboard * 0.7);
        return col;
    }
    else if (material < 2.5)
    {
        // 2 吊顶：灰白 + 方形矿棉板网格
        vec3 base = vec3(0.78, 0.75, 0.63);
        float gx = step(0.94, fract(uv.x * 1.0));
        float gy = step(0.94, fract(uv.y * 1.0));
        float seam = max(gx, gy);
        return base - seam * 0.18 + noise(uv * 8.0) * 0.05;
    }
    // 3 荧光灯面板：自发光暖白
    return vec3(1.0, 0.96, 0.85);
}

void main()
{
    vec3 N = normalize(Normal);
    vec3 albedoColor = albedo(Material);

    // 自发光灯板材质
    if (Material > 2.5)
    {
        vec3 emis = albedoColor * 2.2;
        float dist = length(WorldPos - uViewPos);
        float fogF = 1.0 - exp(-uFogDensity * uFogDensity * dist * dist);
        emis = mix(emis, uFogColor, clamp(fogF, 0.0, 1.0) * 0.5);
        FragColor = vec4(emis, 1.0);
        return;
    }

    // 环境光
    vec3 ambient = albedoColor * 0.18;
    vec3 result  = ambient;

    vec3 viewDir = normalize(uViewPos - WorldPos);

    for (int i = 0; i < uLightCount && i < MAX_LIGHTS; ++i)
    {
        vec3  L    = uLights[i].position - WorldPos;
        float dist = length(L);
        vec3  lDir = L / max(dist, 0.001);

        // 距离衰减（二次衰减）
        float attenuation = uLights[i].intensity /
            (1.0 + 0.08 * dist + 0.03 * dist * dist);
        // 超出照明范围平滑熄灭
        attenuation *= smoothstep(uLights[i].range, uLights[i].range * 0.4, dist);

        // 轻微频闪：个别灯在时间上微微明暗起伏（低恐，不做全屏强闪）
        float flick = 1.0;
        if (mod(float(i), 3.0) == 0.0)
        {
            float f = noise(vec2(float(i) * 13.7, uTime * 6.0));
            flick = mix(0.55, 1.0, smoothstep(0.25, 0.8, f));
        }
        attenuation *= flick;

        float diff = max(dot(N, lDir), 0.0);
        vec3 diffuse = albedoColor * uLights[i].color * diff * attenuation;

        // 微弱高光（Blinn-Phong）
        vec3 h = normalize(lDir + viewDir);
        float spec = pow(max(dot(N, h), 0.0), 16.0) * 0.25 * attenuation;
        vec3 specular = uLights[i].color * spec;

        result += diffuse + specular;
    }

    // 指数雾
    float dist = length(WorldPos - uViewPos);
    float fogFactor = 1.0 - exp(-uFogDensity * uFogDensity * dist * dist);
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    result = mix(result, uFogColor, fogFactor);

    FragColor = vec4(result, 1.0);
}
