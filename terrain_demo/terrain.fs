#version 330 core

in vec3 vColor;
in vec3 vPos;
in float vFlat;

out vec4 FragColor;

void main()
{
    vec3 normal;

    if (vFlat > 0.5) 
    {
        // skirt walls face downward, don't need a derivative
        normal = vec3(0.0, -1.0, 0.0);
    }
    else
    {
        // reconstruct the surface normal from screen space pos derivatives
        vec3 dx = dFdx(vPos);
        vec3 dz = dFdy(vPos);
        
        normal = normalize(cross(dx, dz));
    }

    // simple single directional light with ambient and diffuse
    vec3 lightDir = normalize(vec3(1.0, 2.0, 1.0));
    float light = 0.35 + max(dot(normal, lightDir), 0.0) * 0.65;

    FragColor = vec4(vColor * light, 1.0);
}