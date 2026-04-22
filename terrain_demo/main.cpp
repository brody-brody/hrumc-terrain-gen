#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "noise.h"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include <fstream>
#include <sstream>

// 0 = pure random 
// 1 = gradient noise with linear interpolation
// 2 = gradient noise with smoothstep interpolation
// 3 = fractal brownian motion
static int g_mode = 0;
static int g_octaves = 1;
static bool g_smoothstep = true;
static int g_seed = 42;
static int g_gridN = 64;
static float g_heightScale = 1.0f;

static GLuint g_vao, g_vbo, g_ebo;
static GLuint g_shader;
static int g_idxCount = 0;

static float g_camYaw = 30.f;
static float g_camPitch = 45.f;
static float g_camDist = 6.f;

static bool g_dragging = false;
static double g_lastX = 0;
static double g_lastY = 0;

#pragma region Mesh

struct Vertex { glm::vec3 pos, color; float flat; };

static glm::vec3 heightColor(float h)
{
    float t = h * 0.5f + 0.5f;
    auto mix = [](glm::vec3 a, glm::vec3 b, float f){ return a + (b-a)*f; };

    glm::vec3 deepWater(0.05f, 0.15f, 0.50f);
    glm::vec3 water(0.10f, 0.35f, 0.65f);
    glm::vec3 sand(0.76f, 0.70f, 0.50f);
    glm::vec3 grass(0.25f, 0.55f, 0.20f);
    glm::vec3 rock(0.45f, 0.40f, 0.35f);
    glm::vec3 snow(0.95f, 0.95f, 1.00f);

    if (t < 0.15f) return mix(deepWater, water, t / 0.15f);
    if (t < 0.30f) return mix(water, sand,  (t - 0.15f) / 0.15f);
    if (t < 0.45f) return mix(sand,  grass, (t - 0.30f) / 0.15f);
    if (t < 0.65f) return mix(grass, rock,  (t - 0.45f) / 0.20f);
    if (t < 0.85f) return mix(rock,  snow,  (t - 0.65f) / 0.20f);
    return snow;
}

static void rebuildMesh()
{
    std::vector<Vertex> verts;
    std::vector<unsigned int> idx;
    const float freq = 3.f;

    // hangs below the lowest terrain point, scales with height slider
    const float skirtDepth = -g_heightScale * 1.2f;
    const glm::vec3 skirtColor(0.20f, 0.17f, 0.13f);

    // terrain points set up (not the gradient noise grid)
    int vi = 0;

    for (int j = 0; j <= g_gridN; ++j) {
        for (int i = 0; i <= g_gridN; ++i, ++vi) 
        {
            float s = (float)i / g_gridN;
            float t = (float)j / g_gridN;
            float nx = s * freq, ny = t * freq;

            float height = 0.f;
            switch (g_mode) 
            {
                case 0:
                    height = pureRandom(g_seed, vi);
                    break;
                case 1:
                    height = perlinOctave(nx, ny, g_seed, false);
                    break;
                case 2:
                    height = perlinOctave(nx, ny, g_seed, true);
                    break;
                case 3: 
                    height = fbm(nx, ny, g_seed, g_octaves, g_smoothstep);
                    break;
            }

            verts.push_back({
                { (s - 0.5f) * 4.f, height * g_heightScale, (t - 0.5f) * 4.f },
                heightColor(height),
                0.f
            });
        }
    }

    // terrain indices
    // to be accessed by 

    int W = g_gridN + 1;
    for (int j = 0; j < g_gridN; ++j) 
    {
        for (int i = 0; i < g_gridN; ++i) 
        {
            unsigned tl = j * W + i, tr = tl+1, bl = (j+1)*W+i, br = bl+1;
            idx.insert(idx.end(), { tl, bl, tr, tr, bl, br });
        }
    }

    // skirt rendering (the side walls)
    // drops each edge pair straight down to skirtDepth, giving solid walls

    auto addSkirtQuad = [&](unsigned iTop0, unsigned iTop1) 
    {
        // cloning vertices at the top down to skirtDepth
        unsigned iBot0 = (unsigned)verts.size();
        Vertex v0 = verts[iTop0]; v0.pos.y = skirtDepth; v0.color = skirtColor; v0.flat = 0.f;
        verts.push_back(v0);

        unsigned iBot1 = (unsigned)verts.size();
        Vertex v1 = verts[iTop1]; v1.pos.y = skirtDepth; v1.color = skirtColor; v1.flat = 0.f;
        verts.push_back(v1);

        // wound so normal faces outward
        idx.insert(idx.end(), { iTop0, iBot0, iTop1, iTop1, iBot0, iBot1 });
    };

    // bottom edge (j = 0), left to right
    for (int i = 0; i < g_gridN; ++i)
        addSkirtQuad(i, i + 1);

    // top edge (j = g_gridN), left to right
    for (int i = 0; i < g_gridN; ++i)
        addSkirtQuad(g_gridN*W + i, g_gridN*W + i + 1);

    // left edge (i = 0), bottom to top
    for (int j = 0; j < g_gridN; ++j)
        addSkirtQuad(j*W, (j+1)*W);

    // right edge (i = g_gridN), bottom to top
    for (int j = 0; j < g_gridN; ++j)
        addSkirtQuad(j*W + g_gridN, (j+1)*W + g_gridN);

    g_idxCount = (int)idx.size();

    glBindVertexArray(g_vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned), idx.data(), GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, flat));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

#pragma endregion

#pragma region Shader Building

static std::string readFile(const char* path)
{
    std::ifstream f(path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static GLuint buildProgram()
{
    auto compile = [](GLenum type, const char* filename)
    {
        std::string fullPath = std::string(SOURCE_DIR) + "/" + filename;
        std::string src = readFile(fullPath.c_str());
        const char* cstr = src.c_str();
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &cstr, nullptr);
        glCompileShader(s);

        return s;
    };

    GLuint vs = compile(GL_VERTEX_SHADER, "terrain.vs");
    GLuint fs = compile(GL_FRAGMENT_SHADER, "terrain.fs");
    GLuint p  = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);

    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

#pragma endregion

#pragma region GLFW Callbacks

static void mouseButtonCb(GLFWwindow* w, int btn, int action, int)
{
    if (ImGui::GetIO().WantCaptureMouse) return;

    if (btn == GLFW_MOUSE_BUTTON_LEFT) 
    {
        g_dragging = action == GLFW_PRESS;
        glfwGetCursorPos(w, &g_lastX, &g_lastY);
    }
}

static void cursorPosCb(GLFWwindow*, double x, double y)
{
    if (!g_dragging) return;
    g_camYaw += (float)(x - g_lastX) * 0.4f;
    g_camPitch = glm::clamp(g_camPitch + (float)(y - g_lastY) * 0.4f, 5.f, 89.f);
    g_lastX = x; g_lastY = y;
}

static void scrollCb(GLFWwindow*, double, double dy)
{
    if (ImGui::GetIO().WantCaptureMouse) return;
    g_camDist = glm::clamp(g_camDist - (float)dy * 0.3f, 1.f, 20.f);
}

#pragma endregion

#pragma region Main Loop

int main()
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    // fullscreen-sized window at primary monitor's native resolution
    // this is so it opens nicely during the presentation
    auto* monitor = glfwGetPrimaryMonitor();
    auto* mode = glfwGetVideoMode(monitor);
    glfwWindowHint(GLFW_POSITION_X, 0);
    glfwWindowHint(GLFW_POSITION_Y, 0);
    GLFWwindow* window = glfwCreateWindow(mode->width, mode->height,
        "Math Behind the Mountain", nullptr, nullptr);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    glfwSetMouseButtonCallback(window, mouseButtonCb);
    glfwSetCursorPosCallback(window, cursorPosCb);
    glfwSetScrollCallback(window, scrollCb);

    gladLoadGL((GLADloadfunc)glfwGetProcAddress);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glClearColor(0.10f, 0.10f, 0.14f, 1.f);

    g_shader = buildProgram();
    glGenVertexArrays(1, &g_vao);
    glGenBuffers(1, &g_vbo);
    glGenBuffers(1, &g_ebo);
    rebuildMesh();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 6.f;
    ImGui::GetStyle().FrameRounding = 4.f;
    ImGui::GetStyle().WindowPadding = { 14, 14 };

    // scale ui for bigger displays
    // (my laptop is 4k)
    float xs, ys;
    glfwGetWindowContentScale(window, &xs, &ys);
    float dpi = xs > 1.f ? xs : 1.f;
    ImGui::GetIO().FontGlobalScale = dpi;
    ImGui::GetStyle().ScaleAllSizes(dpi);

    const char* modeNames[] = 
    {
        "Pure Random",
        "Gradient Noise (linear interpolation)",
        "Gradient Noise (smoothstep interpolation)",
        "Fractal Brownian Motion",
    };

    const char* modeDesc[] = 
    {
        "Every vertex gets an independent uniform random value in [-1,1].",

        "Random unit gradient vectors at grid corners.\n"
        "Influence = dot(g_c, P - c) - measures alignment of\n"
        "the offset vector with the gradient.\n\n"
        "Blending uses linear interpolation → creases visible\nat grid boundaries.",

        "Same gradient noise with interpolation, but blending uses the smoothstep function:\n\n"
        "  f(t) = 6t^5 - 15t^4 + 10t^3\n",

        "Each octave doubles frequency (more detail)\n"
        "and halves amplitude (less contribution).",
    };

    int prevMode = g_mode, prevOctaves = g_octaves, prevSeed = g_seed;
    bool prevSmooth = g_smoothstep;

    // height scale affects skirt depth, so also needs a rebuild
    float prevHeightScale = g_heightScale;

    while (!glfwWindowShouldClose(window)) 
    {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Demo Controls");
        ImGui::TextColored({1.f, 0.85f, 0.3f, 1.f}, "Math Behind The Mountain");
        ImGui::TextDisabled("HRUMC 2026");
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Terrain Mode");
        for (int i = 0; i < 4; ++i)
            if (ImGui::RadioButton(modeNames[i], g_mode == i)) g_mode = i;

        ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
        ImGui::TextWrapped("%s", modeDesc[g_mode]);
        ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

        if (g_mode == 3) 
        {
            ImGui::SliderInt("Octaves", &g_octaves, 1, 8);
            ImGui::Checkbox("Smoothstep blending", &g_smoothstep);
            ImGui::Spacing();
        }

        ImGui::SliderInt("Grid Resolution", &g_gridN, 8, 256);
        ImGui::SliderFloat("Height Scale", &g_heightScale, 0.1f, 2.0f);

        if (ImGui::Button("Regenerate"))
            g_seed = (int)(glfwGetTime() * 12345.0) ^ rand();

        ImGui::Spacing();
        ImGui::TextDisabled("Hold left-click to orbit | Scroll to zoom");
        ImGui::End();

        // tracking if anything changed
        bool dirty = g_mode != prevMode || g_octaves != prevOctaves
            || g_smoothstep != prevSmooth || g_seed != prevSeed
            || g_heightScale != prevHeightScale;
        if (dirty) 
        {
            rebuildMesh();
            prevMode = g_mode; prevOctaves = g_octaves;
            prevSmooth = g_smoothstep; prevSeed = g_seed;
            prevHeightScale = g_heightScale;
        }

        int W, H;
        glfwGetFramebufferSize(window, &W, &H);
        glViewport(0, 0, W, H);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float yaw = glm::radians(g_camYaw);
        float pitch = glm::radians(g_camPitch);
        glm::vec3 eye(
            g_camDist * cosf(pitch) * sinf(yaw),
            g_camDist * sinf(pitch),
            g_camDist * cosf(pitch) * cosf(yaw)
        );
        auto mvp = glm::perspective(glm::radians(45.f), (float)W/H, 0.1f, 100.f)
            * glm::lookAt(eye, glm::vec3(0), glm::vec3(0,1,0));

        glUseProgram(g_shader);
        glUniformMatrix4fv(glGetUniformLocation(g_shader, "uMVP"), 1, GL_FALSE, glm::value_ptr(mvp));
        glBindVertexArray(g_vao);
        glDrawElements(GL_TRIANGLES, g_idxCount, GL_UNSIGNED_INT, 0);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glDeleteVertexArrays(1, &g_vao);
    glDeleteBuffers(1, &g_vbo);
    glDeleteBuffers(1, &g_ebo);
    glDeleteProgram(g_shader);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

#pragma endregion