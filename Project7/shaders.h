#ifndef SHADERS_H
#define SHADERS_H

#define _CRT_SECURE_NO_WARNINGS

#include <GL/glew.h>
#include <iostream>

const char* vs_source = "#version 330 core\n"
"layout(location=0) in vec3 p;\n"
"layout(location=1) in vec2 u;\n"
"layout(location=2) in vec3 n;\n"
"layout(location=3) in vec3 t_in_vec;\n"
"layout(location=4) in float t_in;\n"
"layout(location=5) in vec3 instPos;\n"
"uniform mat4 m;\n"
"uniform mat4 v;\n"
"uniform mat4 pr;\n"
"uniform bool isInstanced;\n"
"uniform bool isCloud;\n"
"uniform float time;\n"
"out vec2 uv;\n"
"out vec3 fragPos;\n"
"out float vType;\n"
"out float cloudID;\n"
"out mat3 TBN;\n"
"void main() {\n"
"  vType = t_in;\n"
"  cloudID = float(gl_InstanceID);\n"
"  vec3 posOffset = instPos;\n"
"  if(isCloud) {\n"
"    float id = float(gl_InstanceID);\n"
"    posOffset.x += sin(time * 0.4 + id) * 500.0;\n"
"    posOffset.z += cos(time * 0.3 + id * 1.5) * 500.0;\n"
"    posOffset.y += sin(time * 0.7 + id * 2.0) * 60.0;\n"
"  }\n"
"  vec4 worldPos = isInstanced ? (m * vec4(p, 1.0) + vec4(posOffset, 0.0)) : (m * vec4(p, 1.0));\n"
"  fragPos = vec3(worldPos);\n"
"  uv = u;\n"
"  vec3 T = normalize(vec3(m * vec4(t_in_vec, 0.0)));\n"
"  vec3 N = normalize(vec3(m * vec4(n, 0.0)));\n"
"  T = normalize(T - dot(T, N) * N);\n"
"  vec3 B = cross(N, T);\n"
"  TBN = mat3(T, B, N);\n"
"  gl_Position = pr * v * worldPos;\n"
"}";

const char* fs_source = "#version 330 core\n"
"out vec4 c;\n"
"in vec2 uv;\n"
"in vec3 fragPos;\n"
"in float vType;\n"
"in float cloudID;\n"
"in mat3 TBN;\n"
"uniform sampler2D t;\n"
"uniform sampler2D nm;\n"
"uniform bool useNormalMap;\n"
"uniform bool useTexture;\n"
"uniform vec3 lightDir;\n"
"uniform vec3 lanternPos[12];\n"
"uniform vec3 baseColor;\n"
"uniform float time;\n"
"uniform bool isCloud;\n"
"uniform vec3 spotlightPos;\n"
"uniform vec3 spotlightDir;\n"
"uniform bool spotlightOn;\n"
"float rand(float n) { return fract(sin(n) * 43758.5453123); }\n"
"void main() {\n"
"  vec4 tex = useTexture ? texture(t, uv) : vec4(baseColor, 1.0);\n"
"  if(tex.a < 0.1) discard;\n"
"  if(vType > 0.5) { c = tex; return; }\n"
"  vec3 n;\n"
"  if(useNormalMap) {\n"
"    n = texture(nm, uv).rgb;\n"
"    n = normalize(n * 2.0 - 1.0);\n"
"    n = normalize(TBN * n);\n"
"  } else {\n"
"    n = normalize(TBN[2]);\n"
"  }\n"
"  vec3 ambient = vec3(0.15, 0.15, 0.2);\n"
"  vec3 lighting = ambient + max(dot(n, normalize(lightDir)), 0.0) * 0.5;\n"
"  for(int i = 0; i < 12; i++) {\n"
"    vec3 lPos = lanternPos[i] + vec3(0, 80, 0);\n"
"    float dist = length(lPos - fragPos);\n"
"    float atten = 1.0 / (1.0 + 0.0003 * dist + 0.000005 * (dist * dist));\n"
"    vec3 lightColor = vec3(1.0, 0.85, 0.6);\n"
"    lighting += lightColor * max(dot(n, normalize(lPos - fragPos)), 0.0) * atten * 4.0;\n"
"  }\n"
"  if(spotlightOn) {\n"
"    vec3 toLight = spotlightPos - fragPos;\n"
"    float distToLight = length(toLight);\n"
"    vec3 lightDirNorm = normalize(toLight);\n"
"    float cosTheta = dot(lightDirNorm, normalize(spotlightDir));\n"
"    float spotFactor = 0.0;\n"
"    if(cosTheta > cos(radians(30.0))) {\n"
"      spotFactor = pow(cosTheta, 10.0);\n"
"      float atten = 1.0 / (1.0 + 0.0001 * distToLight + 0.000001 * (distToLight * distToLight));\n"
"      vec3 spotColor = vec3(1.0, 1.0, 0.9);\n"
"      lighting += spotColor * max(dot(n, lightDirNorm), 0.0) * atten * spotFactor * 8.0;\n"
"    }\n"
"  }\n"
"  if(isCloud) {\n"
"    float interval = floor(time * 1.5);\n"
"    float targetCloud = floor(rand(interval) * 10.0);\n"
"    if(abs(cloudID - targetCloud) < 0.1) {\n"
"      float pulse = pow(max(0.0, sin(time * 30.0)), 6.0);\n"
"      vec3 lightningColor = vec3(0.8, 0.9, 1.0);\n"
"      lighting += lightningColor * pulse * 15.0;\n"
"    }\n"
"  }\n"
"  c = vec4(tex.rgb * lighting, tex.a);\n"
"}";

inline unsigned int CreateShaderProgram() {
    unsigned int pvs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(pvs, 1, &vs_source, 0);
    glCompileShader(pvs);

    int success;
    char infoLog[512];
    glGetShaderiv(pvs, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(pvs, 512, NULL, infoLog);
        std::cerr << "Vertex shader compilation failed:\n" << infoLog << std::endl;
    }

    unsigned int pfs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(pfs, 1, &fs_source, 0);
    glCompileShader(pfs);

    glGetShaderiv(pfs, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(pfs, 512, NULL, infoLog);
        std::cerr << "Fragment shader compilation failed:\n" << infoLog << std::endl;
    }

    unsigned int prog = glCreateProgram();
    glAttachShader(prog, pvs);
    glAttachShader(prog, pfs);
    glLinkProgram(prog);

    glGetProgramiv(prog, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(prog, 512, NULL, infoLog);
        std::cerr << "Shader program linking failed:\n" << infoLog << std::endl;
    }

    glDeleteShader(pvs);
    glDeleteShader(pfs);
    return prog;
}

#endif