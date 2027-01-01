#include "EditorUI.h"

#include <imgui.h>
#include <cfloat>

namespace FcEditor
{
    namespace
    {
        void DrawGameObject(const FcEngine::Core::GameObject& object)
        {
            const auto& children = object.GetChildren();
            ImGui::PushID(&object);
            const ImGuiTreeNodeFlags flags = children.empty()
                ? ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen
                : ImGuiTreeNodeFlags_OpenOnArrow;
            const bool expanded = ImGui::TreeNodeEx(object.GetName().c_str(), flags);
            if (expanded && !children.empty())
            {
                for (const auto& child : children)
                    DrawGameObject(*child);
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }

    void ConfigureImGuiLayout()
    {
#ifdef FCEDITOR_LAYOUT_FILE
        ImGui::GetIO().IniFilename = FCEDITOR_LAYOUT_FILE;
#endif
    }

    bool DrawEditorUI(const EditorFrameInfo& frame)
    {
        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_None);

        bool allowCameraControl = false;
        ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(920.0f, 750.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(240.0f, 180.0f), ImVec2(FLT_MAX, FLT_MAX));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("Scene View");
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        if (frame.resizeViewport && avail.x >= 1.0f && avail.y >= 1.0f)
            frame.resizeViewport(static_cast<uint32_t>(avail.x), static_cast<uint32_t>(avail.y));
        if (frame.sceneRendererAvailable && frame.viewportTextureToken != 0 && avail.x >= 1.0f && avail.y >= 1.0f)
            ImGui::Image((ImTextureID)frame.viewportTextureToken, avail);
        else
            ImGui::TextUnformatted("Scene renderer placeholder");
        allowCameraControl = ImGui::IsWindowHovered() &&
            (ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsWindowFocused());
        ImGui::End();
        ImGui::PopStyleVar();

        ImGui::Begin("Hierarchy");
        if (frame.scene)
        {
            ImGui::TextUnformatted("Scene");
            for (const auto& root : frame.scene->GetRoots())
                DrawGameObject(*root);
        }
        else
            ImGui::TextUnformatted("No scene");
        ImGui::End();

        ImGui::Begin("Inspector");
        ImGui::TextUnformatted("Select an object in Hierarchy");
        ImGui::End();

        ImGui::Begin("Toolbar");
        if (frame.isPlaying)
        {
            if (ImGui::Button(*frame.isPlaying ? "Stop" : "Play"))
                *frame.isPlaying = !*frame.isPlaying;
            ImGui::SameLine();
            ImGui::Text("Mode: %s", *frame.isPlaying ? "Play" : "Edit");
        }
        ImGui::End();

        ImGui::Begin("Console");
        ImGui::TextUnformatted("Editor ready");
        ImGui::End();

        ImGui::Begin("FcEngine Status");
        ImGui::Text("Backend: %s", frame.backendName);
        ImGui::Text("Device: %s", frame.deviceName);
        ImGui::Text("Pipeline: %s", frame.rayTracingActive && *frame.rayTracingActive
            ? "DXR Ray Tracing" : "Rasterization");
        ImGui::Text("Ray tracing: %s", frame.supportsRayTracing ? "Supported" : "Unavailable (raster only)");
        if (!frame.supportsRayTracing && frame.rayTracingStatus && frame.rayTracingStatus[0] != '\0')
            ImGui::TextWrapped("DXR unavailable: %s", frame.rayTracingStatus);
        if (frame.rayTracingActive)
        {
            ImGui::BeginDisabled(!frame.supportsRayTracing || (frame.isPlaying && !*frame.isPlaying));
            ImGui::Checkbox("Ray Tracing", frame.rayTracingActive);
            ImGui::EndDisabled();
        }
        ImGui::Text("Viewport: %ux%u", frame.viewportWidth, frame.viewportHeight);
        ImGui::Text("FPS: %.1f", frame.fps);
        ImGui::End();
        return allowCameraControl;
    }
}
