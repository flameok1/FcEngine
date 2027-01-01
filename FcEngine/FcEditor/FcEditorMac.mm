#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_metal.h>
#include "EditorUI.h"
#include "../FcEngine/Rendering/Metal/MetalSceneRenderer.h"

#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

int main()
{
    @autoreleasepool
    {
        if (!glfwInit()){ NSLog(@"FcEditor: GLFW initialization failed"); return 1; }
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        GLFWwindow* window=glfwCreateWindow(1280,800,"FcEditor (macOS)",nullptr,nullptr);
        if(!window){NSLog(@"FcEditor: GLFW could not create the macOS window");glfwTerminate();return 1;}
        NSWindow* nativeWindow=glfwGetCocoaWindow(window); NSView* view=nativeWindow.contentView; view.wantsLayer=YES;
        CAMetalLayer* layer=[CAMetalLayer layer]; id<MTLDevice> device=MTLCreateSystemDefaultDevice();
        if(!device){NSLog(@"FcEditor: no Metal device is available");glfwDestroyWindow(window);glfwTerminate();return 1;}
        layer.device=device; layer.pixelFormat=MTLPixelFormatBGRA8Unorm; layer.framebufferOnly=YES; view.layer=layer;
        id<MTLCommandQueue> queue=[device newCommandQueue]; MetalSceneRenderer renderer;
        if(!queue){NSLog(@"FcEditor: failed to create presentation command queue");glfwDestroyWindow(window);glfwTerminate();return 2;}
        if(!renderer.Initialize(device)){NSLog(@"FcEditor: Metal scene renderer initialization failed; see diagnostic above");glfwDestroyWindow(window);glfwTerminate();return 2;}
        FcEngine::Core::Scene scene=FcEngine::Core::CreateDefaultScene(); FcEngine::Core::Camera camera;
        FcEngine::InputState input{}; bool playing=false; double last=glfwGetTime(), lastMouseX=0,lastMouseY=0;
        IMGUI_CHECKVERSION(); ImGui::CreateContext(); FcEditor::ConfigureImGuiLayout(); ImGui::GetIO().ConfigFlags|=ImGuiConfigFlags_DockingEnable; ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForOther(window,true); ImGui_ImplMetal_Init(device);
        while(!glfwWindowShouldClose(window)){
            glfwPollEvents(); int fw=0,fh=0; glfwGetFramebufferSize(window,&fw,&fh); if(fw<=0||fh<=0)continue;
            const double now=glfwGetTime(); float dt=(float)(now-last); last=now; if(dt>0.1f)dt=0.1f;
            input.forward=glfwGetKey(window,GLFW_KEY_W)==GLFW_PRESS; input.backward=glfwGetKey(window,GLFW_KEY_S)==GLFW_PRESS;
            input.left=glfwGetKey(window,GLFW_KEY_A)==GLFW_PRESS; input.right=glfwGetKey(window,GLFW_KEY_D)==GLFW_PRESS;
            input.up=glfwGetKey(window,GLFW_KEY_E)==GLFW_PRESS; input.down=glfwGetKey(window,GLFW_KEY_Q)==GLFW_PRESS;
            input.rightMouseDown=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS;
            double mx=0,my=0;glfwGetCursorPos(window,&mx,&my);input.mouseDeltaX=(float)(mx-lastMouseX);input.mouseDeltaY=(float)(my-lastMouseY);lastMouseX=mx;lastMouseY=my;
            layer.drawableSize=CGSizeMake(fw,fh); id<CAMetalDrawable> drawable=[layer nextDrawable]; if(!drawable)continue;
            MTLRenderPassDescriptor* pass=[MTLRenderPassDescriptor renderPassDescriptor];pass.colorAttachments[0].texture=drawable.texture;pass.colorAttachments[0].loadAction=MTLLoadActionClear;pass.colorAttachments[0].storeAction=MTLStoreActionStore;pass.colorAttachments[0].clearColor=MTLClearColorMake(0.08,0.09,0.11,1);
            ImGui_ImplMetal_NewFrame(pass); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();
            FcEditor::EditorFrameInfo frame; frame.backendName="Metal Rasterization";frame.deviceName=device.name.UTF8String;frame.rayTracingStatus="Metal ray tracing is not implemented; using rasterization.";frame.isPlaying=&playing;
            frame.sceneRendererAvailable=true;frame.viewportTextureToken=(uintptr_t)(__bridge void*)renderer.ViewportTexture();frame.viewportWidth=renderer.Width();frame.viewportHeight=renderer.Height();frame.fps=ImGui::GetIO().Framerate;
            frame.resizeViewport=[&renderer](uint32_t w,uint32_t h){renderer.Resize(w,h);};
            input.allowCameraControl=FcEditor::DrawEditorUI(frame);
            camera.Update(input,dt);
            renderer.Render(scene,camera,(float)now,playing);
            ImGui::Render();
            id<MTLCommandBuffer> cb=[queue commandBuffer];id<MTLRenderCommandEncoder> enc=[cb renderCommandEncoderWithDescriptor:pass];
            ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(),cb,enc);[enc endEncoding];[cb presentDrawable:drawable];[cb commit];
        }
        ImGui_ImplMetal_Shutdown();ImGui_ImplGlfw_Shutdown();ImGui::DestroyContext();glfwDestroyWindow(window);glfwTerminate();
    }
    return 0;
}
