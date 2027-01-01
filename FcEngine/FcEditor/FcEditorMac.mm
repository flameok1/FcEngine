#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include "EditorUI.h"
#include "../FcEngine/Rendering/RendererFactory.h"
#include "../FcEngine/Rendering/RenderSettings.h"

#import <Cocoa/Cocoa.h>

int main()
{
    @autoreleasepool
    {
        if (!glfwInit()){ NSLog(@"FcEditor: GLFW initialization failed"); return 1; }
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        GLFWwindow* window=glfwCreateWindow(1280,800,"FcEditor (macOS)",nullptr,nullptr);
        if(!window){NSLog(@"FcEditor: GLFW could not create the macOS window");glfwTerminate();return 1;}
        NSWindow* nativeWindow=glfwGetCocoaWindow(window); NSView* view=nativeWindow.contentView;
        std::unique_ptr<FcEngine::Rendering::IRenderer> renderer=FcEngine::Rendering::CreateRenderer();
        int fw=0,fh=0; glfwGetFramebufferSize(window,&fw,&fh);
        if(!renderer->Initialize((__bridge void*)view,(uint32_t)fw,(uint32_t)fh)){NSLog(@"FcEditor: Metal renderer initialization failed");glfwDestroyWindow(window);glfwTerminate();return 2;}
        FcEngine::Core::Scene scene=FcEngine::Core::CreateDefaultScene(); FcEngine::Core::Camera camera;
        FcEngine::InputState input{}; FcEngine::Rendering::RenderSettings renderSettings; double last=glfwGetTime(), start=last, lastMouseX=0,lastMouseY=0;
        IMGUI_CHECKVERSION(); ImGui::CreateContext(); FcEditor::ConfigureImGuiLayout(); ImGui::GetIO().ConfigFlags|=ImGuiConfigFlags_DockingEnable; ImGui::StyleColorsDark();
        if(!renderer->InitImGuiBackend()){NSLog(@"FcEditor: ImGui renderer initialization failed");ImGui::DestroyContext();renderer->Shutdown();glfwDestroyWindow(window);glfwTerminate();return 2;}
        ImGui_ImplGlfw_InitForOther(window,true);
        while(!glfwWindowShouldClose(window)){
            glfwPollEvents(); int fw=0,fh=0; glfwGetFramebufferSize(window,&fw,&fh); if(fw<=0||fh<=0)continue;
            const double now=glfwGetTime(); float dt=(float)(now-last); last=now; if(dt>0.1f)dt=0.1f; renderer->Resize((uint32_t)fw,(uint32_t)fh);
            input.forward=glfwGetKey(window,GLFW_KEY_W)==GLFW_PRESS; input.backward=glfwGetKey(window,GLFW_KEY_S)==GLFW_PRESS;
            input.left=glfwGetKey(window,GLFW_KEY_A)==GLFW_PRESS; input.right=glfwGetKey(window,GLFW_KEY_D)==GLFW_PRESS;
            input.up=glfwGetKey(window,GLFW_KEY_E)==GLFW_PRESS; input.down=glfwGetKey(window,GLFW_KEY_Q)==GLFW_PRESS;
            input.rightMouseDown=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS;
            double mx=0,my=0;glfwGetCursorPos(window,&mx,&my);input.mouseDeltaX=(float)(mx-lastMouseX);input.mouseDeltaY=(float)(my-lastMouseY);lastMouseX=mx;lastMouseY=my;
            renderer->BeginFrame(); renderer->NewFrameImGuiBackend(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();
            const auto capabilities=renderer->GetCapabilities(); FcEditor::EditorFrameInfo frame; frame.backendName=capabilities.backendName.c_str();frame.deviceName=capabilities.deviceName.c_str();frame.rayTracingStatus=capabilities.rayTracingStatus.c_str();
            bool isPlaying=renderSettings.mode==FcEngine::Rendering::EngineMode::Play; frame.isPlaying=&isPlaying;
            frame.sceneRendererAvailable=true;auto viewport=renderer->GetViewportTextureHandle();frame.viewportTextureToken=viewport.token;frame.viewportWidth=renderer->GetViewportWidth();frame.viewportHeight=renderer->GetViewportHeight();frame.fps=ImGui::GetIO().Framerate;
            frame.scene=&scene;
            frame.resizeViewport=[&renderer](uint32_t w,uint32_t h){renderer->ResizeViewport(w,h);};
            input.allowCameraControl=FcEditor::DrawEditorUI(frame);
            camera.Update(input,dt);
            renderSettings.mode=isPlaying?FcEngine::Rendering::EngineMode::Play:FcEngine::Rendering::EngineMode::Edit; renderSettings.SyncMode();
            renderer->RenderScene(scene,camera,renderSettings,(float)(now-start));
            ImGui::Render();
            renderer->RenderUI(ImGui::GetDrawData()); renderer->EndFrame();
        }
        ImGui_ImplGlfw_Shutdown();ImGui::DestroyContext();renderer->ShutdownImGuiBackend();renderer->Shutdown();glfwDestroyWindow(window);glfwTerminate();
    }
    return 0;
}
