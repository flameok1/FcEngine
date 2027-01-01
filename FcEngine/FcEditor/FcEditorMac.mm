#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_metal.h>
#include "EditorUI.h"

#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

int main()
{
    @autoreleasepool
    {
        if (!glfwInit())
            return 1;

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        GLFWwindow* window = glfwCreateWindow(1280, 800, "FcEditor (macOS)", nullptr, nullptr);
        if (!window)
        {
            glfwTerminate();
            return 1;
        }

        NSWindow* nativeWindow = glfwGetCocoaWindow(window);
        NSView* contentView = nativeWindow.contentView;
        contentView.wantsLayer = YES;
        CAMetalLayer* layer = [CAMetalLayer layer];
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (!device)
        {
            glfwDestroyWindow(window);
            glfwTerminate();
            return 1;
        }
        layer.device = device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        layer.framebufferOnly = YES;
        contentView.layer = layer;

        id<MTLCommandQueue> commandQueue = [device newCommandQueue];
        if (!commandQueue)
        {
            glfwDestroyWindow(window);
            glfwTerminate();
            return 1;
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForOther(window, true);
        ImGui_ImplMetal_Init(device);

        while (!glfwWindowShouldClose(window))
        {
            glfwPollEvents();
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            if (width <= 0 || height <= 0)
                continue;

            layer.drawableSize = CGSizeMake(width, height);
            id<CAMetalDrawable> drawable = [layer nextDrawable];
            if (!drawable)
                continue;

            MTLRenderPassDescriptor* renderPass = [MTLRenderPassDescriptor renderPassDescriptor];
            renderPass.colorAttachments[0].texture = drawable.texture;
            renderPass.colorAttachments[0].loadAction = MTLLoadActionClear;
            renderPass.colorAttachments[0].storeAction = MTLStoreActionStore;
            renderPass.colorAttachments[0].clearColor = MTLClearColorMake(0.08, 0.09, 0.11, 1.0);

            ImGui_ImplMetal_NewFrame(renderPass);
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            static bool isPlaying = false;
            FcEditor::EditorFrameInfo editorFrame;
            editorFrame.backendName = "Metal UI / renderer placeholder";
            editorFrame.deviceName = device.name.UTF8String;
            editorFrame.isPlaying = &isPlaying;
            editorFrame.fps = ImGui::GetIO().Framerate;
            editorFrame.sceneRendererAvailable = false;
            FcEditor::DrawEditorUI(editorFrame);
            ImGui::Render();

            id<MTLCommandBuffer> commandBuffer = [commandQueue commandBuffer];
            id<MTLRenderCommandEncoder> encoder = [commandBuffer renderCommandEncoderWithDescriptor:renderPass];
            ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), commandBuffer, encoder);
            [encoder endEncoding];
            [commandBuffer presentDrawable:drawable];
            [commandBuffer commit];
        }

        ImGui_ImplMetal_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
    }
    return 0;
}
