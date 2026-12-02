#include "aethryn/renderer.hpp"

#include "aethryn/assets.hpp"
#include "aethryn/input.hpp"
#include "aethryn/world.hpp"

#include <SDL.h>

#define SOKOL_GLCORE
#include "sokol_gfx.h"
#include "sokol_log.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace aethryn {

namespace {

struct VsParams {
    Mat4 mvp;
    Mat4 model;
};

struct FsParams {
    float baseColor[4];
    float lightDir[4];
    float lightColor[4];
    float ambientColor[4];
};

struct UiVertex {
    float x;
    float y;
    float r;
    float g;
    float b;
    float a;
};

constexpr int kMaxUiVertices = 32768;

const char* kUiVertexShader = R"GLSL(
#version 330
layout(location=0) in vec2 a_pos;
layout(location=1) in vec4 a_color;
out vec4 v_color;
void main() {
    v_color = a_color;
    gl_Position = vec4(a_pos, 0.0, 1.0);
}
)GLSL";

const char* kUiFragmentShader = R"GLSL(
#version 330
in vec4 v_color;
out vec4 frag_color;
void main() {
    frag_color = v_color;
}
)GLSL";

const char* kVertexShader = R"GLSL(
#version 330
layout(location=0) in vec3 a_position;
layout(location=1) in vec3 a_normal;

uniform mat4 mvp;
uniform mat4 model;

out vec3 v_normal;
out vec3 v_world;

void main() {
    vec4 world = model * vec4(a_position, 1.0);
    v_world = world.xyz;
    v_normal = mat3(transpose(inverse(model))) * a_normal;
    gl_Position = mvp * vec4(a_position, 1.0);
}
)GLSL";

const char* kFragmentShader = R"GLSL(
#version 330
uniform vec4 base_color;
uniform vec4 light_dir;
uniform vec4 light_color;
uniform vec4 ambient_color;

in vec3 v_normal;
in vec3 v_world;
out vec4 frag_color;

void main() {
    vec3 n = normalize(v_normal);
    vec3 l = normalize(-light_dir.xyz);
    float diffuse = max(dot(n, l), 0.0);
    float hemisphere = 0.55 + 0.45 * max(n.y, 0.0);
    vec3 ambient = ambient_color.rgb * hemisphere;
    vec3 color = base_color.rgb * (ambient + light_color.rgb * light_color.a * diffuse);
    // Small rim term keeps dark silhouettes readable.
    vec3 viewDir = normalize(vec3(0.0, 0.0, 1.0));
    float rim = pow(1.0 - max(dot(n, viewDir), 0.0), 3.0) * 0.06;
    frag_color = vec4(color + rim, 1.0);
}
)GLSL";

MeshData primitiveMesh(const std::string& name) {
    if (name == "sphere") return makeSphereMesh();
    if (name == "plane") return makePlaneMesh();
    if (name == "cylinder") return makeCylinderMesh();
    return makeCubeMesh();
}

// ---------------------------------------------------------------------------
// Tiny 5x7 bitmap font for the HUD. Each glyph is 7 rows of 5 bits (MSB left).
// ---------------------------------------------------------------------------
struct FontGlyph {
    char c;
    uint8_t rows[7];
};

const FontGlyph kFont[] = {
    {'A', {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}},
    {'B', {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110}},
    {'C', {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110}},
    {'D', {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}},
    {'E', {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111}},
    {'F', {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000}},
    {'G', {0b01110, 0b10001, 0b10000, 0b10111, 0b10001, 0b10001, 0b01110}},
    {'H', {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}},
    {'I', {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b11111}},
    {'J', {0b00111, 0b00010, 0b00010, 0b00010, 0b10010, 0b10010, 0b01100}},
    {'K', {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001}},
    {'L', {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111}},
    {'M', {0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001}},
    {'N', {0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001}},
    {'O', {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}},
    {'P', {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}},
    {'Q', {0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101}},
    {'R', {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001}},
    {'S', {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110}},
    {'T', {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}},
    {'U', {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}},
    {'V', {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100}},
    {'W', {0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001}},
    {'X', {0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001}},
    {'Y', {0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100}},
    {'Z', {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111}},
    {'0', {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110}},
    {'1', {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}},
    {'2', {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111}},
    {'3', {0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110}},
    {'4', {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010}},
    {'5', {0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110}},
    {'6', {0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110}},
    {'7', {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000}},
    {'8', {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110}},
    {'9', {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100}},
    {':', {0b00000, 0b00100, 0b00100, 0b00000, 0b00100, 0b00100, 0b00000}},
    {'/', {0b00001, 0b00010, 0b00010, 0b00100, 0b01000, 0b01000, 0b10000}},
    {'-', {0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000}},
    {'.', {0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00110, 0b00110}},
    {'!', {0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00000, 0b00100}},
    {'?', {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b00000, 0b00100}},
    {'+', {0b00000, 0b00100, 0b00100, 0b11111, 0b00100, 0b00100, 0b00000}},
    {'%', {0b11001, 0b11010, 0b00100, 0b01000, 0b10110, 0b00110, 0b00000}},
};

const FontGlyph* findGlyph(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const FontGlyph& glyph : kFont) {
        if (glyph.c == c) return &glyph;
    }
    return nullptr;
}

float uiTextWidth(const std::string& text, float scale) {
    size_t longest = 0;
    size_t current = 0;
    for (char c : text) {
        if (c == '\n') {
            longest = std::max(longest, current);
            current = 0;
        } else {
            ++current;
        }
    }
    longest = std::max(longest, current);
    return longest == 0 ? 0.0f : (static_cast<float>(longest) * 6.0f - 1.0f) * scale;
}

void pushUiQuad(std::vector<UiVertex>& out, float x0, float y0, float x1, float y1,
                const Color& color, int screenWidth, int screenHeight) {
    if (out.size() + 6 > static_cast<size_t>(kMaxUiVertices)) return;
    const float nx0 = (x0 / static_cast<float>(screenWidth)) * 2.0f - 1.0f;
    const float nx1 = (x1 / static_cast<float>(screenWidth)) * 2.0f - 1.0f;
    const float ny0 = 1.0f - (y0 / static_cast<float>(screenHeight)) * 2.0f;
    const float ny1 = 1.0f - (y1 / static_cast<float>(screenHeight)) * 2.0f;
    const UiVertex vertices[6] = {
        {nx0, ny0, color.r, color.g, color.b, color.a},
        {nx1, ny0, color.r, color.g, color.b, color.a},
        {nx1, ny1, color.r, color.g, color.b, color.a},
        {nx0, ny0, color.r, color.g, color.b, color.a},
        {nx1, ny1, color.r, color.g, color.b, color.a},
        {nx0, ny1, color.r, color.g, color.b, color.a},
    };
    out.insert(out.end(), vertices, vertices + 6);
}

void drawUiText(std::vector<UiVertex>& out, float x, float y, float scale,
                const std::string& text, const Color& color,
                int screenWidth, int screenHeight, bool shadow = true) {
    if (shadow) {
        drawUiText(out, x + 1.5f, y + 1.5f, scale, text,
                   Color{0.0f, 0.0f, 0.0f, color.a * 0.75f},
                   screenWidth, screenHeight, false);
    }

    float cursorX = x;
    float cursorY = y;
    const float pixel = scale;
    for (char c : text) {
        if (c == '\n') {
            cursorX = x;
            cursorY += 8.0f * scale;
            continue;
        }
        if (c == ' ') {
            cursorX += 6.0f * scale;
            continue;
        }
        const FontGlyph* glyph = findGlyph(c);
        if (!glyph) {
            cursorX += 6.0f * scale;
            continue;
        }
        for (int row = 0; row < 7; ++row) {
            int col = 0;
            const uint8_t bits = glyph->rows[row];
            while (col < 5) {
                const bool set = (bits & (1u << (4 - col))) != 0;
                if (!set) {
                    ++col;
                    continue;
                }
                int run = 1;
                while (col + run < 5 && (bits & (1u << (4 - (col + run)))) != 0) {
                    ++run;
                }
                pushUiQuad(out,
                           cursorX + static_cast<float>(col) * pixel,
                           cursorY + static_cast<float>(row) * pixel,
                           cursorX + static_cast<float>(col + run) * pixel,
                           cursorY + static_cast<float>(row + 1) * pixel,
                           color, screenWidth, screenHeight);
                col += run;
            }
        }
        cursorX += 6.0f * scale;
    }
}

void buildHud(const HudState& hud, int width, int height, std::vector<UiVertex>& out) {
    if (!hud.visible && !hud.crosshair) return;

    const Color white{0.92f, 0.96f, 1.0f, 0.95f};
    const Color shadow{0.0f, 0.0f, 0.0f, 0.7f};

    if (hud.crosshair) {
        const float cx = static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(height) * 0.5f;
        const Color cross{0.85f, 0.95f, 1.0f, 0.9f};
        pushUiQuad(out, cx - 14.0f, cy - 1.0f, cx - 4.0f, cy + 1.0f, cross, width, height);
        pushUiQuad(out, cx + 4.0f, cy - 1.0f, cx + 14.0f, cy + 1.0f, cross, width, height);
        pushUiQuad(out, cx - 1.0f, cy - 14.0f, cx + 1.0f, cy - 4.0f, cross, width, height);
        pushUiQuad(out, cx - 1.0f, cy + 4.0f, cx + 1.0f, cy + 14.0f, cross, width, height);
    }

    if (hud.hitMarker > 0.0f) {
        const float cx = static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(height) * 0.5f;
        const float alpha = std::min(1.0f, hud.hitMarker * 8.0f);
        const Color hit{1.0f, 0.3f, 0.2f, alpha};
        pushUiQuad(out, cx - 20.0f, cy - 12.0f, cx - 11.0f, cy - 10.0f, hit, width, height);
        pushUiQuad(out, cx + 11.0f, cy - 12.0f, cx + 20.0f, cy - 10.0f, hit, width, height);
        pushUiQuad(out, cx - 20.0f, cy + 10.0f, cx - 11.0f, cy + 12.0f, hit, width, height);
        pushUiQuad(out, cx + 11.0f, cy + 10.0f, cx + 20.0f, cy + 12.0f, hit, width, height);
    }

    if (!hud.visible) return;

    drawUiText(out, 24.0f, 22.0f, 3.0f, "SCORE " + std::to_string(hud.score),
               white, width, height);
    drawUiText(out, 24.0f, 52.0f, 2.0f, "WAVE " + std::to_string(hud.wave),
               Color{0.65f, 0.85f, 1.0f, 0.95f}, width, height);

    const float barWidth = 260.0f;
    const float barHeight = 16.0f;
    const float barX = 24.0f;
    const float barY = static_cast<float>(height) - 40.0f;
    const float healthRatio = hud.healthMax > 0.0f
        ? std::clamp(hud.health / hud.healthMax, 0.0f, 1.0f)
        : 0.0f;
    drawUiText(out, barX, barY - 28.0f, 2.0f,
               "HP " + std::to_string(static_cast<int>(std::round(hud.health))),
               white, width, height);
    pushUiQuad(out, barX, barY, barX + barWidth, barY + barHeight,
               Color{0.0f, 0.0f, 0.0f, 0.55f}, width, height);
    Color healthColor = healthRatio > 0.5f
        ? Color{0.25f, 0.85f, 0.4f, 0.95f}
        : (healthRatio > 0.25f ? Color{1.0f, 0.7f, 0.2f, 0.95f}
                               : Color{1.0f, 0.25f, 0.2f, 0.95f});
    pushUiQuad(out, barX + 2.0f, barY + 2.0f,
               barX + 2.0f + (barWidth - 4.0f) * healthRatio, barY + barHeight - 2.0f,
               healthColor, width, height);

    const std::string ammoText = "AMMO " + std::to_string(hud.ammo) +
                                 " / " + std::to_string(hud.ammoReserve);
    const float ammoScale = 2.5f;
    const float ammoWidth = uiTextWidth(ammoText, ammoScale);
    drawUiText(out, static_cast<float>(width) - 24.0f - ammoWidth,
               static_cast<float>(height) - 46.0f, ammoScale, ammoText,
               white, width, height);

    if (!hud.message.empty()) {
        const float messageScale = 4.0f;
        const float messageWidth = uiTextWidth(hud.message, messageScale);
        const float messageX = (static_cast<float>(width) - messageWidth) * 0.5f;
        const float messageY = static_cast<float>(height) * 0.30f;
        pushUiQuad(out, messageX - 20.0f, messageY - 14.0f,
                   messageX + messageWidth + 20.0f, messageY + 7.0f * messageScale + 14.0f,
                   Color{0.0f, 0.0f, 0.0f, 0.45f}, width, height);
        drawUiText(out, messageX, messageY, messageScale, hud.message, white, width, height);
    }
}

} // namespace

struct Renderer::Impl {
    struct GpuMesh {
        sg_buffer vertexBuffer{};
        sg_buffer indexBuffer{};
        int indexCount = 0;
        bool valid = false;
    };

    SDL_Window* window = nullptr;
    SDL_GLContext glContext = nullptr;
    sg_shader shader{};
    sg_pipeline pipeline{};
    sg_shader uiShader{};
    sg_pipeline uiPipeline{};
    sg_buffer uiBuffer{};
    bool initialized = false;
    bool escapeQuits = false;
    bool mouseCaptured = false;
    int width = 1280;
    int height = 720;
    Color clearColor{0.075f, 0.095f, 0.14f, 1.0f};
    std::map<std::string, std::unique_ptr<GpuMesh>> meshes;
    std::map<std::string, bool> warnedAssets;

    void destroyGpuMesh(GpuMesh& mesh) {
        if (!mesh.valid) return;
        if (sg_query_buffer_state(mesh.vertexBuffer) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_buffer(mesh.vertexBuffer);
        }
        if (sg_query_buffer_state(mesh.indexBuffer) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_buffer(mesh.indexBuffer);
        }
        mesh.valid = false;
    }

    bool createShaderAndPipeline(std::string& error) {
        sg_shader_desc shaderDesc{};
        shaderDesc.vertex_func.source = kVertexShader;
        shaderDesc.vertex_func.entry = "main";
        shaderDesc.fragment_func.source = kFragmentShader;
        shaderDesc.fragment_func.entry = "main";
        shaderDesc.attrs[0].base_type = SG_SHADERATTRBASETYPE_FLOAT;
        shaderDesc.attrs[0].glsl_name = "a_position";
        shaderDesc.attrs[1].base_type = SG_SHADERATTRBASETYPE_FLOAT;
        shaderDesc.attrs[1].glsl_name = "a_normal";

        shaderDesc.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
        shaderDesc.uniform_blocks[0].size = static_cast<uint32_t>(sizeof(VsParams));
        shaderDesc.uniform_blocks[0].layout = SG_UNIFORMLAYOUT_STD140;
        shaderDesc.uniform_blocks[0].glsl_uniforms[0].type = SG_UNIFORMTYPE_MAT4;
        shaderDesc.uniform_blocks[0].glsl_uniforms[0].array_count = 1;
        shaderDesc.uniform_blocks[0].glsl_uniforms[0].glsl_name = "mvp";
        shaderDesc.uniform_blocks[0].glsl_uniforms[1].type = SG_UNIFORMTYPE_MAT4;
        shaderDesc.uniform_blocks[0].glsl_uniforms[1].array_count = 1;
        shaderDesc.uniform_blocks[0].glsl_uniforms[1].glsl_name = "model";

        shaderDesc.uniform_blocks[1].stage = SG_SHADERSTAGE_FRAGMENT;
        shaderDesc.uniform_blocks[1].size = static_cast<uint32_t>(sizeof(FsParams));
        shaderDesc.uniform_blocks[1].layout = SG_UNIFORMLAYOUT_STD140;
        const char* fsNames[4] = {"base_color", "light_dir",
                                  "light_color", "ambient_color"};
        for (int i = 0; i < 4; ++i) {
            shaderDesc.uniform_blocks[1].glsl_uniforms[i].type = SG_UNIFORMTYPE_FLOAT4;
            shaderDesc.uniform_blocks[1].glsl_uniforms[i].array_count = 1;
            shaderDesc.uniform_blocks[1].glsl_uniforms[i].glsl_name = fsNames[i];
        }

        shader = sg_make_shader(&shaderDesc);
        if (sg_query_shader_state(shader) != SG_RESOURCESTATE_VALID) {
            error = "failed to create the AETHRYN shader (see log above)";
            return false;
        }

        sg_pipeline_desc pipelineDesc{};
        pipelineDesc.shader = shader;
        pipelineDesc.layout.buffers[0].stride = static_cast<int>(sizeof(MeshVertex));
        pipelineDesc.layout.attrs[0].buffer_index = 0;
        pipelineDesc.layout.attrs[0].offset = 0;
        pipelineDesc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3;
        pipelineDesc.layout.attrs[1].buffer_index = 0;
        pipelineDesc.layout.attrs[1].offset = static_cast<int>(sizeof(float) * 3);
        pipelineDesc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT3;
        pipelineDesc.index_type = SG_INDEXTYPE_UINT32;
        pipelineDesc.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
        pipelineDesc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
        pipelineDesc.depth.write_enabled = true;
        pipelineDesc.color_count = 1;
        pipelineDesc.colors[0].pixel_format = SG_PIXELFORMAT_RGBA8;
        pipelineDesc.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
        pipelineDesc.cull_mode = SG_CULLMODE_NONE;
        pipelineDesc.sample_count = 1;

        pipeline = sg_make_pipeline(&pipelineDesc);
        if (sg_query_pipeline_state(pipeline) != SG_RESOURCESTATE_VALID) {
            error = "failed to create the AETHRYN render pipeline (see log above)";
            return false;
        }

        sg_shader_desc uiShaderDesc{};
        uiShaderDesc.vertex_func.source = kUiVertexShader;
        uiShaderDesc.vertex_func.entry = "main";
        uiShaderDesc.fragment_func.source = kUiFragmentShader;
        uiShaderDesc.fragment_func.entry = "main";
        uiShaderDesc.attrs[0].base_type = SG_SHADERATTRBASETYPE_FLOAT;
        uiShaderDesc.attrs[0].glsl_name = "a_pos";
        uiShaderDesc.attrs[1].base_type = SG_SHADERATTRBASETYPE_FLOAT;
        uiShaderDesc.attrs[1].glsl_name = "a_color";
        uiShader = sg_make_shader(&uiShaderDesc);
        if (sg_query_shader_state(uiShader) != SG_RESOURCESTATE_VALID) {
            error = "failed to create the AETHRYN HUD shader (see log above)";
            return false;
        }

        sg_pipeline_desc uiPipelineDesc{};
        uiPipelineDesc.shader = uiShader;
        uiPipelineDesc.layout.buffers[0].stride = static_cast<int>(sizeof(UiVertex));
        uiPipelineDesc.layout.attrs[0].buffer_index = 0;
        uiPipelineDesc.layout.attrs[0].offset = 0;
        uiPipelineDesc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;
        uiPipelineDesc.layout.attrs[1].buffer_index = 0;
        uiPipelineDesc.layout.attrs[1].offset = static_cast<int>(sizeof(float) * 2);
        uiPipelineDesc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT4;
        uiPipelineDesc.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
        uiPipelineDesc.depth.compare = SG_COMPAREFUNC_ALWAYS;
        uiPipelineDesc.depth.write_enabled = false;
        uiPipelineDesc.color_count = 1;
        uiPipelineDesc.colors[0].pixel_format = SG_PIXELFORMAT_RGBA8;
        uiPipelineDesc.colors[0].blend.enabled = true;
        uiPipelineDesc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
        uiPipelineDesc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        uiPipelineDesc.colors[0].blend.op_rgb = SG_BLENDOP_ADD;
        uiPipelineDesc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
        uiPipelineDesc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        uiPipelineDesc.colors[0].blend.op_alpha = SG_BLENDOP_ADD;
        uiPipelineDesc.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
        uiPipelineDesc.cull_mode = SG_CULLMODE_NONE;
        uiPipelineDesc.sample_count = 1;
        uiPipeline = sg_make_pipeline(&uiPipelineDesc);
        if (sg_query_pipeline_state(uiPipeline) != SG_RESOURCESTATE_VALID) {
            error = "failed to create the AETHRYN HUD pipeline (see log above)";
            return false;
        }

        sg_buffer_desc uiBufferDesc{};
        uiBufferDesc.usage.vertex_buffer = true;
        uiBufferDesc.usage.write_transient = true;
        uiBufferDesc.size = static_cast<size_t>(kMaxUiVertices) * sizeof(UiVertex);
        uiBuffer = sg_make_buffer(&uiBufferDesc);
        if (sg_query_buffer_state(uiBuffer) != SG_RESOURCESTATE_VALID) {
            error = "failed to create the AETHRYN HUD buffer (see log above)";
            return false;
        }
        return true;
    }

    GpuMesh* uploadMesh(const std::string& key, const MeshData& data) {
        if (data.vertices.empty() || data.indices.empty()) {
            return nullptr;
        }
        auto mesh = std::make_unique<GpuMesh>();
        sg_buffer_desc vertexDesc{};
        vertexDesc.data = sg_range{data.vertices.data(), data.vertices.size() * sizeof(MeshVertex)};
        mesh->vertexBuffer = sg_make_buffer(&vertexDesc);
        if (sg_query_buffer_state(mesh->vertexBuffer) != SG_RESOURCESTATE_VALID) {
            return nullptr;
        }

        sg_buffer_desc indexDesc{};
        indexDesc.usage.vertex_buffer = false;
        indexDesc.usage.index_buffer = true;
        indexDesc.data = sg_range{data.indices.data(), data.indices.size() * sizeof(uint32_t)};
        mesh->indexBuffer = sg_make_buffer(&indexDesc);
        if (sg_query_buffer_state(mesh->indexBuffer) != SG_RESOURCESTATE_VALID) {
            sg_destroy_buffer(mesh->vertexBuffer);
            return nullptr;
        }
        mesh->indexCount = static_cast<int>(data.indices.size());
        mesh->valid = true;
        GpuMesh* result = mesh.get();
        meshes[key] = std::move(mesh);
        return result;
    }

    GpuMesh* getPrimitive(const std::string& primitive) {
        const std::string key = "primitive:" + primitive;
        auto it = meshes.find(key);
        if (it != meshes.end()) {
            return it->second.get();
        }
        return uploadMesh(key, primitiveMesh(primitive));
    }

    GpuMesh* getMeshForEntity(Entity& entity, const std::string& assetRoot,
                              std::map<std::string, bool>& warned) {
        const std::string asset = getStringField(entity, "Mesh", "asset", "");
        if (!asset.empty()) {
            const std::string resolved = resolveAssetPath(assetRoot, asset);
            const std::string key = "asset:" + resolved;
            auto it = meshes.find(key);
            if (it != meshes.end()) {
                return it->second.get();
            }
            if (warned.find(resolved) != warned.end()) {
                return getPrimitive("cube");
            }
            MeshData data;
            std::string error;
            if (loadMeshFile(resolved, data, error)) {
                return uploadMesh(key, data);
            }
            if (warned.find(resolved) == warned.end()) {
                warned[resolved] = true;
                std::fprintf(stderr, "[aethryn] asset warning: %s; using cube fallback\n", error.c_str());
            }
            return getPrimitive("cube");
        }
        return getPrimitive(getStringField(entity, "Mesh", "primitive", "cube"));
    }
};

Renderer::Renderer() : impl_(std::make_unique<Impl>()) {}

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::init(const Config& config, std::string& error) {
    if (impl_->initialized) return true;

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        error = std::string("SDL_Init failed: ") + SDL_GetError();
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    if (config.resizable) {
        flags |= SDL_WINDOW_RESIZABLE;
    }
    if (config.alwaysOnTop) {
        flags |= SDL_WINDOW_ALWAYS_ON_TOP;
    }
    impl_->window = SDL_CreateWindow(config.title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     config.width, config.height, flags);
    if (!impl_->window) {
        error = std::string("SDL_CreateWindow failed: ") + SDL_GetError();
        SDL_Quit();
        return false;
    }

    SDL_RaiseWindow(impl_->window);

    impl_->glContext = SDL_GL_CreateContext(impl_->window);
    if (!impl_->glContext) {
        error = std::string("SDL_GL_CreateContext failed: ") + SDL_GetError();
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
        SDL_Quit();
        return false;
    }
    SDL_GL_MakeCurrent(impl_->window, impl_->glContext);
    SDL_GL_SetSwapInterval(config.vsync ? 1 : 0);

    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_GL_GetDrawableSize(impl_->window, &drawableWidth, &drawableHeight);
    impl_->width = std::max(1, drawableWidth);
    impl_->height = std::max(1, drawableHeight);
    impl_->escapeQuits = config.escapeQuits;
    impl_->clearColor = config.clearColor;

    sg_desc desc{};
    desc.environment.defaults.color_format = SG_PIXELFORMAT_RGBA8;
    desc.environment.defaults.depth_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    desc.environment.defaults.sample_count = 1;
    desc.logger.func = slog_func;
    sg_setup(&desc);
    if (!sg_isvalid()) {
        error = "sokol_gfx initialization failed";
        SDL_GL_DeleteContext(impl_->glContext);
        impl_->glContext = nullptr;
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
        SDL_Quit();
        return false;
    }

    if (!impl_->createShaderAndPipeline(error)) {
        sg_shutdown();
        SDL_GL_DeleteContext(impl_->glContext);
        impl_->glContext = nullptr;
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
        SDL_Quit();
        return false;
    }

    impl_->initialized = true;
    return true;
}

void Renderer::shutdown() {
    if (!impl_) return;
    for (auto& [key, mesh] : impl_->meshes) {
        (void)key;
        if (mesh) impl_->destroyGpuMesh(*mesh);
    }
    impl_->meshes.clear();
    if (impl_->mouseCaptured) {
        SDL_SetRelativeMouseMode(SDL_FALSE);
        SDL_ShowCursor(SDL_ENABLE);
        impl_->mouseCaptured = false;
    }
    if (impl_->initialized) {
        if (sg_query_pipeline_state(impl_->uiPipeline) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_pipeline(impl_->uiPipeline);
        }
        if (sg_query_shader_state(impl_->uiShader) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_shader(impl_->uiShader);
        }
        if (sg_query_buffer_state(impl_->uiBuffer) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_buffer(impl_->uiBuffer);
        }
        if (sg_query_pipeline_state(impl_->pipeline) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_pipeline(impl_->pipeline);
        }
        if (sg_query_shader_state(impl_->shader) != SG_RESOURCESTATE_INVALID) {
            sg_destroy_shader(impl_->shader);
        }
        sg_shutdown();
        impl_->initialized = false;
    }
    if (impl_->glContext) {
        SDL_GL_DeleteContext(impl_->glContext);
        impl_->glContext = nullptr;
    }
    if (impl_->window) {
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
    }
    SDL_Quit();
}

bool Renderer::processEvents(InputState& input, bool& quit) {
    if (input.mouseCaptureRequested() != impl_->mouseCaptured) {
        impl_->mouseCaptured = input.mouseCaptureRequested();
        SDL_SetRelativeMouseMode(impl_->mouseCaptured ? SDL_TRUE : SDL_FALSE);
        SDL_ShowCursor(impl_->mouseCaptured ? SDL_DISABLE : SDL_ENABLE);
    }

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                quit = true;
                break;
            case SDL_KEYDOWN:
                if (event.key.repeat) break;
                input.setKey(event.key.keysym.scancode, true);
                if (impl_->escapeQuits && event.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
                    quit = true;
                }
                break;
            case SDL_KEYUP:
                input.setKey(event.key.keysym.scancode, false);
                break;
            case SDL_MOUSEMOTION:
                input.setMousePosition(static_cast<float>(event.motion.x), static_cast<float>(event.motion.y));
                input.addMouseDelta(static_cast<float>(event.motion.xrel), static_cast<float>(event.motion.yrel));
                break;
            case SDL_MOUSEBUTTONDOWN:
                input.setMouseButton(event.button.button, true);
                break;
            case SDL_MOUSEBUTTONUP:
                input.setMouseButton(event.button.button, false);
                break;
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                    event.window.event == SDL_WINDOWEVENT_RESIZED) {
                    int drawableWidth = 0;
                    int drawableHeight = 0;
                    SDL_GL_GetDrawableSize(impl_->window, &drawableWidth, &drawableHeight);
                    impl_->width = std::max(1, drawableWidth);
                    impl_->height = std::max(1, drawableHeight);
                }
                break;
            default:
                break;
        }
    }
    return !quit;
}

void Renderer::beginFrame(const Config& config) {
    (void)config;
}

void Renderer::render(World& world, const CameraState& camera, const LightState& light,
                      const HudState& hud, const std::string& assetRoot, float ambient) {
    if (!impl_->initialized || impl_->width <= 0 || impl_->height <= 0) {
        return;
    }

    std::vector<UiVertex> uiVertices;
    uiVertices.reserve(4096);
    buildHud(hud, impl_->width, impl_->height, uiVertices);
    if (!uiVertices.empty()) {
        sg_write_buffer_desc writeDesc{};
        writeDesc.src.data = sg_range{uiVertices.data(), uiVertices.size() * sizeof(UiVertex)};
        writeDesc.dst.buffer = impl_->uiBuffer;
        writeDesc.dst.offset = 0;
        sg_write_buffer_transient(&writeDesc);
    }

    sg_pass pass{};
    pass.action.colors[0].load_action = SG_LOADACTION_CLEAR;
    pass.action.colors[0].store_action = SG_STOREACTION_STORE;
    pass.action.colors[0].clear_value = {impl_->clearColor.r, impl_->clearColor.g,
                                         impl_->clearColor.b, impl_->clearColor.a};
    pass.action.depth.load_action = SG_LOADACTION_CLEAR;
    pass.action.depth.clear_value = 1.0f;
    pass.swapchain.width = impl_->width;
    pass.swapchain.height = impl_->height;
    pass.swapchain.sample_count = 1;
    pass.swapchain.color_format = SG_PIXELFORMAT_RGBA8;
    pass.swapchain.depth_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    pass.swapchain.gl.framebuffer = 0;
    sg_begin_pass(&pass);

    const float aspect = static_cast<float>(impl_->width) / static_cast<float>(impl_->height);
    const Mat4 projection = Mat4::perspective(radians(camera.fov), aspect,
                                              std::max(0.01f, camera.nearPlane),
                                              std::max(camera.nearPlane + 0.01f, camera.farPlane));
    const Mat4 view = Mat4::lookAt(camera.position, camera.lookAt, {0.0f, 1.0f, 0.0f});
    const Mat4 viewProjection = projection * view;

    Vec3 lightDirection = light.direction;
    if (lightDirection.lengthSq() < 1e-8f) lightDirection = {0.0f, -1.0f, 0.0f};
    lightDirection = lightDirection.normalized();

    sg_apply_pipeline(impl_->pipeline);

    for (Entity* entity : world.all()) {
        if (!entity || !world.getComponent(*entity, "Mesh")) continue;
        if (!getBoolField(*entity, "Mesh", "visible", true)) continue;

        const Vec3 position = getVec3Field(*entity, "Transform", "position", {});
        const Vec3 rotation = getVec3Field(*entity, "Transform", "rotation", {});
        const Vec3 scale = getVec3Field(*entity, "Transform", "scale", {1.0f, 1.0f, 1.0f});
        const Mat4 model = Mat4::translation(position) *
                           Mat4::rotationEulerDegrees(rotation) *
                           Mat4::scale(scale);

        Impl::GpuMesh* mesh = impl_->getMeshForEntity(*entity, assetRoot, impl_->warnedAssets);
        if (!mesh || !mesh->valid) continue;

        VsParams vsParams;
        vsParams.mvp = viewProjection * model;
        vsParams.model = model;

        Color color{0.78f, 0.82f, 0.90f, 1.0f};
        if (const Value* colorValue = getField(*entity, "Mesh", "color")) {
            if (colorValue->isColor()) {
                color = colorValue->color;
            } else if (colorValue->isVec3()) {
                color = Color{colorValue->vec.x, colorValue->vec.y, colorValue->vec.z, 1.0f};
            }
        }

        FsParams fsParams{};
        fsParams.baseColor[0] = color.r;
        fsParams.baseColor[1] = color.g;
        fsParams.baseColor[2] = color.b;
        fsParams.baseColor[3] = 1.0f;
        fsParams.lightDir[0] = lightDirection.x;
        fsParams.lightDir[1] = lightDirection.y;
        fsParams.lightDir[2] = lightDirection.z;
        fsParams.lightDir[3] = 0.0f;
        fsParams.lightColor[0] = light.color.r;
        fsParams.lightColor[1] = light.color.g;
        fsParams.lightColor[2] = light.color.b;
        fsParams.lightColor[3] = std::clamp(light.intensity, 0.0f, 8.0f);
        fsParams.ambientColor[0] = ambient * 0.55f;
        fsParams.ambientColor[1] = ambient * 0.65f;
        fsParams.ambientColor[2] = ambient * 0.85f;
        fsParams.ambientColor[3] = 1.0f;

        sg_range vsRange{&vsParams, sizeof(vsParams)};
        sg_range fsRange{&fsParams, sizeof(fsParams)};
        sg_apply_uniforms(0, &vsRange);
        sg_apply_uniforms(1, &fsRange);

        sg_bindings bindings{};
        bindings.vertex_buffers[0] = mesh->vertexBuffer;
        bindings.index_buffer = mesh->indexBuffer;
        sg_apply_bindings(&bindings);
        sg_draw(0, mesh->indexCount, 1);
    }

    if (!uiVertices.empty()) {
        sg_apply_pipeline(impl_->uiPipeline);
        sg_bindings uiBindings{};
        uiBindings.vertex_buffers[0] = impl_->uiBuffer;
        sg_apply_bindings(&uiBindings);
        sg_draw(0, static_cast<int>(uiVertices.size()), 1);
    }

    sg_end_pass();
    sg_commit();
    SDL_GL_SwapWindow(impl_->window);
}

void Renderer::endFrame() {}

void Renderer::setTitle(const std::string& title) {
    if (impl_->window) {
        SDL_SetWindowTitle(impl_->window, title.c_str());
    }
}

bool Renderer::valid() const {
    return impl_ && impl_->initialized;
}

int Renderer::width() const {
    return impl_ ? impl_->width : 0;
}

int Renderer::height() const {
    return impl_ ? impl_->height : 0;
}

} // namespace aethryn
