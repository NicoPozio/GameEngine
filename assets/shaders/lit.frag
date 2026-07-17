#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform sampler2D texture_diffuse;
uniform bool  useTexture;
uniform vec3  objectColor;
uniform vec3  viewPos;

uniform vec3 ambientColor;
uniform vec3 dirLightDirection;
uniform vec3 dirLightColor;

uniform bool  fogEnabled;
uniform vec3  fogColor;
uniform float fogDensity;

uniform sampler2D shadowMap;
uniform mat4      lightSpaceMatrix;

#define MAX_LIGHTS 8
struct PointLight {
    vec3  position;
    vec3  color;
    float constant;
    float linear;
    float quadratic;
};
uniform int        numLights;
uniform PointLight lights[MAX_LIGHTS];

// --- deve stare PRIMA di calcDirLight, che la usa ---
float calcShadow(vec3 norm, vec3 lightDir) {
    vec4 posLight = lightSpaceMatrix * vec4(FragPos, 1.0);
    vec3 proj = posLight.xyz / posLight.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0) return 0.0;

    float bias = max(0.005 * (1.0 - dot(norm, lightDir)), 0.0005);
    float shadow = 0.0;
    vec2 texel = 1.0 / textureSize(shadowMap, 0);
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++) {
            float d = texture(shadowMap, proj.xy + vec2(x, y) * texel).r;
            shadow += (proj.z - bias > d) ? 1.0 : 0.0;
        }
    return shadow / 9.0;
}

vec3 calcDirLight(vec3 norm, vec3 viewDir) {
    vec3 lightDir = normalize(-dirLightDirection);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    float shadow = calcShadow(norm, lightDir);
    return (1.0 - shadow) * (diff + 0.5 * spec) * dirLightColor;
}

vec3 calcPointLight(PointLight light, vec3 norm, vec3 viewDir) {
    vec3 lightDir = normalize(light.position - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    float dist = length(light.position - FragPos);
    float att = 1.0 / (light.constant + light.linear * dist + light.quadratic * dist * dist);
    return (diff * light.color + 0.5 * spec * light.color) * att;
}

void main() {
    vec4 tex = texture(texture_diffuse, TexCoords);
    if (useTexture && tex.a < 0.5) discard;   // scarta i pixel trasparenti (foglie ritagliate)
    vec3 baseColor = useTexture ? tex.rgb : objectColor;
    vec3 norm    = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    vec3 lighting = ambientColor;
    lighting += calcDirLight(norm, viewDir);
    for (int i = 0; i < numLights; i++)
        lighting += calcPointLight(lights[i], norm, viewDir);

    vec3 color = lighting * baseColor;

    if (fogEnabled) {
        float dist = length(viewPos - FragPos);
        float f = clamp(exp(-fogDensity * dist), 0.0, 1.0);
        color = mix(fogColor, color, f);
    }

    FragColor = vec4(color, 1.0);
}