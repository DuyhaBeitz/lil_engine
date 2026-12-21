#include "Render/Texture3D.hpp"
#include "Render/Frame.hpp"
#include "TexturePass.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cstddef>
#include <vector>

namespace Lil::Render {
    namespace {
        struct Quad {
            Vector3 center, right, up;
            Color tint;
            unsigned int texture;
            float depth;
        };

        std::vector<Quad> quads;
        bool inScene = false;
        Vector3 forward;
        Quaternion cameraRotation;

        void Submit(unsigned int texture, Vector3 position, Quaternion rotation, Vector3 scale, Color color, bool billboard) {
            if (!color.a || !scale.x || !scale.y) return;
            if (billboard) {
                Quaternion spin = {0, 0, rotation.z, rotation.w};
                rotation = QuaternionLength(spin) > 0.00001f
                    ? QuaternionMultiply(cameraRotation, QuaternionNormalize(spin))
                    : cameraRotation;
            }
            Vector3 right = Vector3RotateByQuaternion({scale.x, 0, 0}, rotation);
            Vector3 up = Vector3RotateByQuaternion({0, scale.y, 0}, rotation);
            quads.push_back({position, right, up, color, texture, Vector3DotProduct(position, forward)});
        }

        void SubmitInstances(const Assets::Texture& key, std::span<const InstanceInfo> instances, bool billboard) {
            if (!inScene || instances.empty()) return;
            auto* texture = Assets::GetTextureData(key);
            if (!texture) return;
            for (const auto& i : instances)
                Submit(texture->id, i.position, i.rotation, i.scale, i.color, billboard);
        }

        // A private VAO keeps instance divisors off the models' mesh attributes.
        constexpr Vector2 corners[] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        Shader shader{};
        unsigned int vao = 0, vertices = 0, instances = 0;
        constexpr int batchSize = 4096;

        void InitBatch() {
            int gl = rlGetVersion();
            if (gl != RL_OPENGL_33 && gl != RL_OPENGL_43 && gl != RL_OPENGL_ES_30) return;
            const std::string header = gl == RL_OPENGL_ES_30 ? "#version 300 es\nprecision highp float;\n" : "#version 330\n";
            const auto vs = header + R"(
                layout(location = 0) in vec2 corner;
                layout(location = 1) in vec3 center;
                layout(location = 2) in vec3 rightAxis;
                layout(location = 3) in vec3 upAxis;
                layout(location = 4) in vec4 tint;
                uniform mat4 mvp;
                out vec2 uv;
                out vec4 color;
                void main() {
                    vec3 p = center + (corner.x - 0.5)*rightAxis + (corner.y - 0.5)*upAxis;
                    gl_Position = mvp*vec4(p, 1.0);
                    uv = vec2(corner.x, 1.0 - corner.y);
                    color = tint;
                })";
            const auto fs = header + R"(
                uniform sampler2D texture0;
                in vec2 uv;
                in vec4 color;
                out vec4 result;
                void main() { result = texture(texture0, uv)*color; })";
            shader = LoadShaderFromMemory(vs.c_str(), fs.c_str());
            if (!shader.id || shader.id == rlGetShaderIdDefault()) return;
            vao = rlLoadVertexArray();
            if (!vao) return;
            rlEnableVertexArray(vao);
            vertices = rlLoadVertexBuffer(corners, sizeof(corners), false);
            rlSetVertexAttribute(0, 2, RL_FLOAT, false, sizeof(Vector2), 0);
            rlEnableVertexAttribute(0);
            instances = rlLoadVertexBuffer(nullptr, batchSize*sizeof(Quad), true);
            rlSetVertexAttribute(1, 3, RL_FLOAT, false, sizeof(Quad), offsetof(Quad, center));
            rlSetVertexAttribute(2, 3, RL_FLOAT, false, sizeof(Quad), offsetof(Quad, right));
            rlSetVertexAttribute(3, 3, RL_FLOAT, false, sizeof(Quad), offsetof(Quad, up));
            rlSetVertexAttribute(4, 4, RL_UNSIGNED_BYTE, true, sizeof(Quad), offsetof(Quad, tint));
            for (int i = 1; i <= 4; ++i) {
                rlEnableVertexAttribute(i);
                rlSetVertexAttributeDivisor(i, 1);
            }
            rlDisableVertexArray();
            rlDisableVertexBuffer();
        }

        void DrawInstanced() {
            rlEnableShader(shader.id);
            rlSetUniformMatrix(shader.locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
            rlActiveTextureSlot(0);
            rlEnableVertexArray(vao);
            for (size_t first = 0; first < quads.size();) {
                auto texture = quads[first].texture;
                size_t end = first + 1;
                while (end < quads.size() && end - first < batchSize && quads[end].texture == texture) ++end;
                int count = int(end - first);
                rlEnableTexture(texture);
                rlUpdateVertexBuffer(instances, &quads[first], count*sizeof(Quad), 0);
                rlDrawVertexArrayInstanced(0, 6, count);
                first = end;
            }
            rlDisableTexture();
            rlDisableVertexArray();
            rlDisableShader();
        }

        // GL 2.1 / ES 2.0 use raylib's regular vertex batch.
        void DrawFallback() {
            for (const auto& q : quads) {
                rlCheckRenderBatchLimit(4);
                rlSetTexture(q.texture);
                rlBegin(RL_QUADS);
                rlColor4ub(q.tint.r, q.tint.g, q.tint.b, q.tint.a);
                for (int index : {0, 1, 2, 5}) {
                    auto c = corners[index];
                    auto offset = Vector3Add(Vector3Scale(q.right, c.x - 0.5f), Vector3Scale(q.up, c.y - 0.5f));
                    auto p = Vector3Add(q.center, offset);
                    rlTexCoord2f(c.x, 1 - c.y);
                    rlVertex3f(p.x, p.y, p.z);
                }
                rlEnd();
            }
            rlSetTexture(0);
            rlDrawRenderBatchActive();
        }
    }

    void BeginTexturePass(const Camera3D& camera) {
        quads.clear();
        inScene = true;
        forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        cameraRotation = QuaternionFromMatrix(MatrixTranspose(GetCameraMatrix(camera)));
    }

    void EndTexturePass() {
        inScene = false;
        if (quads.empty()) return;
        // Preserve submission order at equal depth and blend back to front.
        std::stable_sort(quads.begin(), quads.end(), [](const Quad& a, const Quad& b) { return a.depth > b.depth; });
        BeginOverlay();
        rlDrawRenderBatchActive();
        rlDisableBackfaceCulling();
        rlDisableDepthMask();
        if (!shader.id) InitBatch();
        if (vao) DrawInstanced();
        else DrawFallback();
        rlEnableDepthMask();
        rlEnableBackfaceCulling();
        EndOverlay();
    }

    void UnloadTexturePass() {
        if (vao) rlUnloadVertexArray(vao);
        if (vertices) rlUnloadVertexBuffer(vertices);
        if (instances) rlUnloadVertexBuffer(instances);
        if (shader.id && shader.id != rlGetShaderIdDefault()) UnloadShader(shader);
        shader = {};
        vao = vertices = instances = 0;
        inScene = false;
        quads.clear();
    }

    void DrawTexture3D(const Assets::Texture& texture, const Transform& t, Color tint) {
        InstanceInfo info(t.translation, t.rotation, t.scale, tint);
        DrawTexture3DInstanced(texture, {&info, 1});
    }

    void DrawTexture3DInstanced(const Assets::Texture& texture, std::span<const InstanceInfo> instances) {
        SubmitInstances(texture, instances, false);
    }

    void DrawBillboard3D(const Assets::Texture& texture, const Transform& t, Color tint) {
        InstanceInfo info(t.translation, t.rotation, t.scale, tint);
        DrawBillboard3DInstanced(texture, {&info, 1});
    }

    void DrawBillboard3DInstanced(const Assets::Texture& texture, std::span<const InstanceInfo> instances) {
        SubmitInstances(texture, instances, true);
    }
}
