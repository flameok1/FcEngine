#import "MetalSceneRenderer.h"
#import <Cocoa/Cocoa.h>
#include "../../Core/Model.h"
#include "../RendererFactory.h"
#include <imgui.h>
#include <imgui_impl_metal.h>
#include <vector>

namespace
{
<<<<<<< HEAD
struct Vertex { FMath::Vector3 position; FMath::Vector4 color; FMath::Vector3 normal; };
struct Uniforms { FMath::Matrix4 mvp; FMath::Matrix4 world; FMath::Vector4 cameraPosition; FMath::Vector4 tint; FMath::Vector4 material; FMath::Vector4 key; FMath::Vector4 keyColor; FMath::Vector4 fill; FMath::Vector4 fillColor; FMath::Vector4 pointPosition[3]; FMath::Vector4 pointColor[3]; };
=======
struct Vertex { FMath::Vector3 position; FMath::Vector3 normal; };
struct Uniforms { FMath::Matrix4 mvp; FMath::Matrix4 world; FMath::Vector4 tint; FMath::Vector4 key; FMath::Vector4 keyColor; FMath::Vector4 fill; FMath::Vector4 fillColor; FMath::Vector4 pointPosition[3]; FMath::Vector4 pointColor[3]; };
>>>>>>> Mac

const char* ShaderSource = R"METAL(
#include <metal_stdlib>
using namespace metal;
struct V { float3 p [[attribute(0)]]; float4 color [[attribute(1)]]; float3 n [[attribute(2)]]; };
struct U { float4x4 mvp; float4x4 world; float4 cameraPosition; float4 tint; float4 material; float4 key; float4 keyColor; float4 fill; float4 fillColor; float4 pointPosition[3]; float4 pointColor[3]; };
struct O { float4 p [[position]]; float3 world; float3 normal; float4 color; };
vertex O scene_vertex(V v [[stage_in]], constant U& u [[buffer(1)]]) {
 O o; float4 wp=u.world*float4(v.p,1); o.p=u.mvp*float4(v.p,1); o.world=wp.xyz;
 float3 a=u.world[0].xyz; float3 b=u.world[1].xyz; float3 c=u.world[2].xyz;
 float determinant=dot(a,cross(b,c));
 float3x3 normalMatrix=float3x3(cross(b,c)/determinant,cross(c,a)/determinant,cross(a,b)/determinant);
 o.normal=normalize(normalMatrix*v.n); o.color=v.color*u.tint; return o;
}
fragment float4 scene_fragment(O i [[stage_in]], constant U& u [[buffer(1)]]) {
 float3 n=normalize(i.normal); float3 base=i.color.rgb;
 if (i.color.r<0.05) {
   float2 cell=abs(fract(i.world.xz)-0.5); float width=max(max(fwidth(i.world.x),fwidth(i.world.z)),0.012);
   float line=1.0-smoothstep(width,width*1.8,min(cell.x,cell.y));
   float axisX=1.0-smoothstep(0.025,0.055,abs(i.world.x)); float axisZ=1.0-smoothstep(0.025,0.055,abs(i.world.z));
   base+=line*float3(0.055,0.09,0.13); base=mix(base,float3(0.12,0.34,0.48),max(axisX,axisZ)*0.8);
   base=mix(base,float3(0.025,0.04,0.07),saturate(length(i.world.xz)/22.0)*0.75);
 }
 float roughness=clamp(u.material.x,0.04,1.0); float metallic=saturate(u.material.y);
 float specularPower=mix(128.0,8.0,roughness*roughness); float3 view=normalize(u.cameraPosition.xyz-i.world);
 float3 f0=mix(float3(0.04),base,metallic); float3 c=base*0.075;
 float3 key=normalize(u.key.xyz); float3 fill=normalize(u.fill.xyz);
 c+=base*u.keyColor.rgb*max(dot(n,key),0.0)*u.key.w; c+=base*u.fillColor.rgb*max(dot(n,fill),0.0)*u.fill.w;
 c+=f0*u.keyColor.rgb*pow(max(dot(n,normalize(key+view)),0.0),specularPower)*u.key.w;
 for(uint p=0;p<3;p++) { float3 delta=u.pointPosition[p].xyz-i.world; float d=length(delta); float3 l=delta/max(d,0.001); float falloff=saturate(1.0-d/max(u.pointColor[p].w,0.001)); float attenuation=falloff*falloff/(1.0+0.12*d*d); float3 radiance=u.pointColor[p].rgb*u.pointPosition[p].w*attenuation; float diffuse=max(dot(n,l),0.0); float spec=pow(max(dot(n,normalize(l+view)),0.0),specularPower); c+=base*(1.0-metallic)*diffuse*radiance+f0*spec*radiance; }
 c+=base*u.material.z; c+=pow(1.0-saturate(dot(n,view)),5.0)*float3(0.08,0.19,0.32)*(1.0-roughness*0.55);
 float3 mapped=c/(1.0+c); return float4(pow(saturate(mapped),float3(1.0/2.2)),i.color.a);
}
)METAL";
}

bool MetalSceneRenderer::Initialize(void* nativeWindowHandle, uint32_t width, uint32_t height)
{
    NSView* view = (__bridge NSView*)nativeWindowHandle;
    if (!view) return false;
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device) return false;
    m_layer = [CAMetalLayer layer];
    m_layer.device = device;
    m_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    m_layer.framebufferOnly = YES;
    view.wantsLayer = YES;
    view.layer = m_layer;
    m_capabilities.backendName = "Metal Rasterization";
    m_capabilities.deviceName = device.name.UTF8String ?: "Metal device";
    m_capabilities.rayTracingStatus = "Metal ray tracing is not implemented; using rasterization.";
    if (!InitializeDevice(device)) return false;
    Resize(width, height);
    ResizeViewport(width, height);
    return true;
}

bool MetalSceneRenderer::InitializeDevice(id<MTLDevice> device)
{
    m_device=device; m_queue=[device newCommandQueue]; if(!m_queue){ NSLog(@"Metal renderer: failed to create command queue"); return false; }
    NSError* error=nil; NSString* source=[NSString stringWithUTF8String:ShaderSource];
    id<MTLLibrary> library=[device newLibraryWithSource:source options:nil error:&error]; if(!library){ NSLog(@"Metal shader compile failed: %@",error); return false; }
    MTLRenderPipelineDescriptor* desc=[MTLRenderPipelineDescriptor new];
    desc.vertexFunction=[library newFunctionWithName:@"scene_vertex"]; desc.fragmentFunction=[library newFunctionWithName:@"scene_fragment"];
    desc.colorAttachments[0].pixelFormat=MTLPixelFormatBGRA8Unorm; desc.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
    MTLVertexDescriptor* vd=[MTLVertexDescriptor vertexDescriptor]; vd.attributes[0].format=MTLVertexFormatFloat3; vd.attributes[0].offset=offsetof(Vertex,position); vd.attributes[0].bufferIndex=0;
    vd.attributes[1].format=MTLVertexFormatFloat4; vd.attributes[1].offset=offsetof(Vertex,color); vd.attributes[1].bufferIndex=0;
    vd.attributes[2].format=MTLVertexFormatFloat3; vd.attributes[2].offset=offsetof(Vertex,normal); vd.attributes[2].bufferIndex=0; vd.layouts[0].stride=sizeof(Vertex); desc.vertexDescriptor=vd;
    m_pipeline=[device newRenderPipelineStateWithDescriptor:desc error:&error]; if(!m_pipeline){ NSLog(@"Metal pipeline creation failed: %@",error); return false; }
    MTLDepthStencilDescriptor* ds=[MTLDepthStencilDescriptor new]; ds.depthCompareFunction=MTLCompareFunctionLess; ds.depthWriteEnabled=YES; m_depthState=[device newDepthStencilStateWithDescriptor:ds];
<<<<<<< HEAD
    const FcEngine::Core::BuiltinMeshArray data=FcEngine::Core::CreateBuiltinMeshes();
    for(size_t i=0;i<data.size();++i){ std::vector<Vertex> verts; if(data[i].indices.empty()){ verts.reserve(data[i].vertices.size()); for(const auto& v:data[i].vertices) verts.push_back({v.position,v.color,v.normal}); }else{ verts.reserve(data[i].indices.size()); for(auto index:data[i].indices) verts.push_back({data[i].vertices[index].position,data[i].vertices[index].color,data[i].vertices[index].normal}); } if(verts.empty()){ NSLog(@"Metal renderer: mesh %zu has no vertices",i);return false;} m_vertexCounts[i]=verts.size(); m_meshes[i]=[device newBufferWithBytes:verts.data() length:verts.size()*sizeof(Vertex) options:MTLResourceStorageModeShared]; if(!m_meshes[i]){ NSLog(@"Metal renderer: failed to create mesh buffer %zu (%zu bytes)",i,verts.size()*sizeof(Vertex)); return false; } }
    Resize(1280,720); return true;
=======
    const auto data=FcEngine::Core::CreateBuiltinMeshes();
    m_meshes.resize(data.size()); m_vertexCounts.resize(data.size());
    for(size_t i=0;i<data.size();++i){ std::vector<Vertex> verts; if(data[i].indices.empty()){ verts.reserve(data[i].vertices.size()); for(const auto& v:data[i].vertices) verts.push_back({v.position,v.normal}); }else{ verts.reserve(data[i].indices.size()); for(auto index:data[i].indices) verts.push_back({data[i].vertices[index].position,data[i].vertices[index].normal}); } if(verts.empty()){ NSLog(@"Metal renderer: mesh %zu has no vertices",i);return false;} m_vertexCounts[i]=verts.size(); m_meshes[i]=[device newBufferWithBytes:verts.data() length:verts.size()*sizeof(Vertex) options:MTLResourceStorageModeShared]; if(!m_meshes[i]){ NSLog(@"Metal renderer: failed to create mesh buffer %zu (%zu bytes)",i,verts.size()*sizeof(Vertex)); return false; } }
    return true;
}

void MetalSceneRenderer::Shutdown()
{
    ShutdownImGuiBackend();
    m_presentEncoder = nil; m_presentCommandBuffer = nil; m_drawable = nil;
    m_color = nil; m_depth = nil; m_layer = nil; m_queue = nil; m_device = nil;
>>>>>>> Mac
}

void MetalSceneRenderer::Resize(uint32_t width,uint32_t height)
{
    m_windowWidth = std::max(1u, width); m_windowHeight = std::max(1u, height);
    if (m_layer) m_layer.drawableSize = CGSizeMake(m_windowWidth, m_windowHeight);
}

void MetalSceneRenderer::ResizeViewport(uint32_t width, uint32_t height)
{
    width=std::max(1u,width); height=std::max(1u,height); if(width==m_width&&height==m_height&&m_color) return; m_width=width;m_height=height; ++m_viewportGeneration;
    MTLTextureDescriptor* c=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:width height:height mipmapped:NO]; c.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead; c.storageMode=MTLStorageModePrivate; m_color=[m_device newTextureWithDescriptor:c];
    MTLTextureDescriptor* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float width:width height:height mipmapped:NO]; d.usage=MTLTextureUsageRenderTarget; d.storageMode=MTLStorageModePrivate; m_depth=[m_device newTextureWithDescriptor:d];
}

void MetalSceneRenderer::BeginFrame()
{
<<<<<<< HEAD
    if(!m_color||!m_depth) return; FcEngine::Core::RenderQueue queue; scene.Render(queue,playMode?elapsedSeconds:0); queue.SortForBatching();
    MTLRenderPassDescriptor* pass=[MTLRenderPassDescriptor renderPassDescriptor]; pass.colorAttachments[0].texture=m_color; pass.colorAttachments[0].loadAction=MTLLoadActionClear; pass.colorAttachments[0].storeAction=MTLStoreActionStore; pass.colorAttachments[0].clearColor=MTLClearColorMake(0.08,0.10,0.14,1);
=======
    if (!m_layer) return;
    m_layer.drawableSize = CGSizeMake(m_windowWidth, m_windowHeight);
    m_drawable = [m_layer nextDrawable];
    if (!m_drawable) return;
    m_presentPass = [MTLRenderPassDescriptor renderPassDescriptor];
    m_presentPass.colorAttachments[0].texture = m_drawable.texture;
    m_presentPass.colorAttachments[0].loadAction = MTLLoadActionClear;
    m_presentPass.colorAttachments[0].storeAction = MTLStoreActionStore;
    m_presentPass.colorAttachments[0].clearColor = MTLClearColorMake(0.08, 0.09, 0.11, 1);
}

void MetalSceneRenderer::RenderScene(const FcEngine::Core::Scene& scene,const FcEngine::Core::Camera& camera,
    const FcEngine::Rendering::RenderSettings& settings,float elapsedSeconds)
{
    if(!m_color||!m_depth) return; const bool playMode = settings.mode == FcEngine::Rendering::EngineMode::Play; const float sceneTime = playMode ? elapsedSeconds : 0.0f; FcEngine::Core::RenderQueue queue; scene.Render(queue,sceneTime); queue.SortForBatching();
    MTLRenderPassDescriptor* pass=[MTLRenderPassDescriptor renderPassDescriptor]; pass.colorAttachments[0].texture=m_color; pass.colorAttachments[0].loadAction=MTLLoadActionClear; pass.colorAttachments[0].storeAction=MTLStoreActionStore; pass.colorAttachments[0].clearColor=MTLClearColorMake(0.08,0.09,0.11,1);
>>>>>>> Mac
    pass.depthAttachment.texture=m_depth; pass.depthAttachment.loadAction=MTLLoadActionClear; pass.depthAttachment.storeAction=MTLStoreActionDontCare; pass.depthAttachment.clearDepth=1;
    id<MTLCommandBuffer> cb=[m_queue commandBuffer]; id<MTLRenderCommandEncoder> enc=[cb renderCommandEncoderWithDescriptor:pass]; [enc setRenderPipelineState:m_pipeline]; [enc setDepthStencilState:m_depthState];
    FMath::Matrix4 vp=FMath::Multiply(camera.GetViewMatrix(),camera.GetProjectionMatrix((float)m_width/(float)m_height));
    Uniforms u{}; u.key=scene.keyLightDirectionIntensity; u.keyColor=scene.keyLightColor; u.fill=scene.fillLightDirectionIntensity; u.fillColor=scene.fillLightColor;
    std::vector<FcEngine::Core::PointLight> lights; scene.CollectPointLights(lights,sceneTime);
    for(size_t i=0;i<3;++i){ if(i<lights.size()){const auto& l=lights[i];u.pointPosition[i]={l.position.x,l.position.y,l.position.z,l.intensity};u.pointColor[i]={l.color.x,l.color.y,l.color.z,l.radius};}else{u.pointPosition[i]={0,0,0,0};u.pointColor[i]={0,0,0,1};} }
<<<<<<< HEAD
    for(const auto& item:queue.items){ size_t idx=(size_t)item.model; if(idx>=5||!m_meshes[idx])continue; u.world=item.world; u.mvp=FMath::Multiply(item.world,vp); u.cameraPosition={camera.position.x,camera.position.y,camera.position.z,1.0f}; u.tint=item.tint; u.material=item.material; [enc setVertexBuffer:m_meshes[idx] offset:0 atIndex:0]; [enc setVertexBytes:&u length:sizeof(u) atIndex:1]; [enc setFragmentBytes:&u length:sizeof(u) atIndex:1]; [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:m_vertexCounts[idx]]; }
=======
    for(const auto& item:queue.items){ size_t idx=(size_t)item.model; if(idx>=m_meshes.size()||!m_meshes[idx])continue; u.world=item.world; u.mvp=FMath::Multiply(item.world,vp); u.tint=item.tint; [enc setVertexBuffer:m_meshes[idx] offset:0 atIndex:0]; [enc setVertexBytes:&u length:sizeof(u) atIndex:1]; [enc setFragmentBytes:&u length:sizeof(u) atIndex:1]; [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:m_vertexCounts[idx]]; }
>>>>>>> Mac
    [enc endEncoding]; [cb commit]; [cb waitUntilCompleted];
}

void MetalSceneRenderer::RenderUI(ImDrawData* drawData)
{
    if (!m_drawable || !m_presentPass || !m_queue || !drawData) return;
    m_presentCommandBuffer = [m_queue commandBuffer];
    m_presentEncoder = [m_presentCommandBuffer renderCommandEncoderWithDescriptor:m_presentPass];
    ImGui_ImplMetal_RenderDrawData(drawData, m_presentCommandBuffer, m_presentEncoder);
    [m_presentEncoder endEncoding];
    m_presentEncoder = nil;
}

void MetalSceneRenderer::EndFrame()
{
    if (m_presentCommandBuffer && m_drawable)
    {
        [m_presentCommandBuffer presentDrawable:m_drawable];
        [m_presentCommandBuffer commit];
    }
    m_presentCommandBuffer = nil; m_drawable = nil; m_presentPass = nil;
}

FcEngine::Rendering::ViewportImageHandle MetalSceneRenderer::GetViewportTextureHandle() const
{
    return { (uintptr_t)(__bridge void*)m_color, m_viewportGeneration };
}

bool MetalSceneRenderer::InitImGuiBackend()
{
    if (!m_device) return false;
    ImGui_ImplMetal_Init(m_device);
    m_imguiBackendInitialized = true;
    return true;
}

void MetalSceneRenderer::ShutdownImGuiBackend()
{
    if (m_imguiBackendInitialized) ImGui_ImplMetal_Shutdown();
    m_imguiBackendInitialized = false;
}

void MetalSceneRenderer::NewFrameImGuiBackend()
{
    if (m_presentPass && m_imguiBackendInitialized) ImGui_ImplMetal_NewFrame(m_presentPass);
}

namespace FcEngine::Rendering
{
    std::unique_ptr<IRenderer> CreateRenderer()
    {
        return std::make_unique<MetalSceneRenderer>();
    }
}
