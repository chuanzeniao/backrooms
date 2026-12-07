#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec3 Color;

#define MAX_LIGHTS 64

uniform sampler2D uTexWall;
uniform sampler2D uTexFloor;
uniform sampler2D uTexCeil;

uniform vec3  uViewPos;
uniform vec3  uFogColor;
uniform float uFogDensity;

uniform int   uLightCount;
uniform vec3  uLightPos[MAX_LIGHTS];
uniform vec3  uLightColor[MAX_LIGHTS];
uniform float uLightLinear[MAX_LIGHTS];
uniform float uLightQuad[MAX_LIGHTS];
uniform float uLightIntensity[MAX_LIGHTS];

uniform float uAmbient;

uniform int   uEmissive;        // 1 -> unlit emissive glow (light fixture)
uniform float uTexScale;

// Choose texture coordinates from world position based on the surface normal.
vec2 worldUV(vec3 p, vec3 n)
{
    vec3 a = abs(n);
    if (a.y > 0.5)      return p.xz * uTexScale;   // floor / ceiling
    else if (a.x > 0.5) return p.zy * uTexScale;   // wall facing +-x
    else                return p.xy * uTexScale;   // wall facing +-z
}

void main()
{
    if (uEmissive == 1)
    {
        FragColor = vec4(Color, 1.0);
        return;
    }

    vec3 N = normalize(Normal);
    vec3 V = normalize(uViewPos - FragPos);

    // Pick the procedural surface texture from the face orientation.
    vec3 albedo;
    vec2 uv = worldUV(FragPos, N);
    if (N.y > 0.5)           albedo = texture(uTexFloor, uv).rgb;  // carpet
    else if (N.y < -0.5)     albedo = texture(uTexCeil, uv).rgb;   // ceiling tiles
    else                     albedo = texture(uTexWall, uv).rgb;   // wallpaper

    vec3 result = uAmbient * albedo;

    for (int i = 0; i < MAX_LIGHTS; ++i)
    {
        if (i >= uLightCount) break;
        float intensity = uLightIntensity[i];
        if (intensity <= 0.002) continue;

        vec3 toLight = uLightPos[i] - FragPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);

        // Distance attenuation: 1 / (1 + linear*d + quadratic*d^2)
        float atten = 1.0 / (1.0 + uLightLinear[i] * dist + uLightQuad[i] * dist * dist);
        atten *= intensity;

        float diff = max(dot(N, L), 0.0);

        // Blinn-Phong specular
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 32.0);

        result += uLightColor[i] * atten * (diff * albedo + spec * vec3(0.5));
    }

    // Exponential fog
    float fogFactor = exp(-uFogDensity * length(uViewPos - FragPos));
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    vec3 color = mix(uFogColor, result, fogFactor);

    FragColor = vec4(color, 1.0);
}
