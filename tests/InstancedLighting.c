#include <lil3d/lil3d.h>
#include <raymath.h>
#include <stdio.h>

static int CenterBrightness(LIL3D_Mesh mesh, LIL3D_InstanceBuffer instances, RenderTexture target)
{
    Camera3D camera = { { 0, 0, 3 }, { 0 }, { 0, 1, 0 }, 45, CAMERA_PERSPECTIVE };
    BeginDrawing();
    LIL3D_BeginEx(camera, target);
    LIL3D_DrawMeshInstanced(mesh, LIL3D_GetDefaultMaterial(), instances, 1);
    LIL3D_End();
    EndDrawing();

    Image image = LoadImageFromTexture(target.texture);
    Color center = GetImageColor(image, image.width/2, image.height/2);
    UnloadImage(image);
    return center.r + center.g + center.b;
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(64, 64, "Instanced lighting");
    if (!LIL3D_Init(64, 64) || !LIL3D_HasHardwareInstancing()) return 1;

    RenderTexture target = LoadRenderTexture(64, 64);
    LIL3D_Mesh mesh = LIL3D_GenMeshCube(1, 1, 1);
    LIL3D_InstanceBuffer instances = LIL3D_LoadInstanceBuffer(1);
    Matrix transform = MatrixIdentity();
    LIL3D_UpdateInstanceBuffer(instances, &transform, 1);

    // Reuse the same VAO. The front face should stay lit after a shadow pass.
    int ambient = CenterBrightness(mesh, instances, target);
    LIL3D_Light light = LIL3D_CreateLight(LIL3D_LIGHT_DIR);
    LIL3D_SetLightDirection(light, (Vector3){ 0, 0, -1 });
    LIL3D_SetLightActive(light, true);
    LIL3D_DisableShadow(light);
    int lit = CenterBrightness(mesh, instances, target);
    LIL3D_EnableShadow(light);
    int shadows = CenterBrightness(mesh, instances, target);
    LIL3D_DisableShadow(light);
    int after = CenterBrightness(mesh, instances, target);
    printf("Ambient %d, lit %d, shadows %d, after %d\n", ambient, lit, shadows, after);

    LIL3D_DestroyLight(light);
    LIL3D_UnloadInstanceBuffer(instances);
    LIL3D_UnloadMesh(mesh);
    UnloadRenderTexture(target);
    LIL3D_Close();
    CloseWindow();
    return (lit > ambient && shadows > ambient && after > ambient) ? 0 : 1;
}
