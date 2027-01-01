#import "MetalSceneRenderer.h"
#include "../../Core/Model.h"
#include <array>
#include <vector>

namespace
{
struct Vertex { FMath::Vector3 position; FMath::Vector4 color; FMath::Vector3 normal; };
struct Uniforms { FMath::Matrix4 mvp; FMath::Matrix4 world; FMath::Vector4 cameraPosition; FMath::Vector4 tint; FMath::Vector4 material; FMath::Vector4 key; FMath::Vector4 keyColor; FMath::Vector4 fill; FMath::Vector4 fillColor; FMath::Vector4 pointPosition[3]; FMath::Vector4 pointColor[3]; };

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

bool MetalSceneRenderer::Initialize(id<MTLDevice> device)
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
    const FcEngine::Core::BuiltinMeshArray data=FcEngine::Core::CreateBuiltinMeshes();
    for(size_t i=0;i<data.size();++i){ std::vector<Vertex> verts; if(data[i].indices.empty()){ verts.reserve(data[i].vertices.size()); for(const auto& v:data[i].vertices) verts.push_back({v.position,v.color,v.normal}); }else{ verts.reserve(data[i].indices.size()); for(auto index:data[i].indices) verts.push_back({data[i].vertices[index].position,data[i].vertices[index].color,data[i].vertices[index].normal}); } if(verts.empty()){ NSLog(@"Metal renderer: mesh %zu has no vertices",i);return false;} m_vertexCounts[i]=verts.size(); m_meshes[i]=[device newBufferWithBytes:verts.data() length:verts.size()*sizeof(Vertex) options:MTLResourceStorageModeShared]; if(!m_meshes[i]){ NSLog(@"Metal renderer: failed to create mesh buffer %zu (%zu bytes)",i,verts.size()*sizeof(Vertex)); return false; } }
    Resize(1280,720); return true;
}

void MetalSceneRenderer::Resize(uint32_t width,uint32_t height)
{
    width=std::max(1u,width); height=std::max(1u,height); if(width==m_width&&height==m_height&&m_color) return; m_width=width;m_height=height;
    MTLTextureDescriptor* c=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:width height:height mipmapped:NO]; c.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead; c.storageMode=MTLStorageModePrivate; m_color=[m_device newTextureWithDescriptor:c];
    MTLTextureDescriptor* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float width:width height:height mipmapped:NO]; d.usage=MTLTextureUsageRenderTarget; d.storageMode=MTLStorageModePrivate; m_depth=[m_device newTextureWithDescriptor:d];
}

void MetalSceneRenderer::Render(const FcEngine::Core::Scene& scene,const FcEngine::Core::Camera& camera,float elapsedSeconds,bool playMode)
{
    if(!m_color||!m_depth) return; FcEngine::Core::RenderQueue queue; scene.Render(queue,playMode?elapsedSeconds:0); queue.SortForBatching();
    MTLRenderPassDescriptor* pass=[MTLRenderPassDescriptor renderPassDescriptor]; pass.colorAttachments[0].texture=m_color; pass.colorAttachments[0].loadAction=MTLLoadActionClear; pass.colorAttachments[0].storeAction=MTLStoreActionStore; pass.colorAttachments[0].clearColor=MTLClearColorMake(0.08,0.10,0.14,1);
    pass.depthAttachment.texture=m_depth; pass.depthAttachment.loadAction=MTLLoadActionClear; pass.depthAttachment.storeAction=MTLStoreActionDontCare; pass.depthAttachment.clearDepth=1;
    id<MTLCommandBuffer> cb=[m_queue commandBuffer]; id<MTLRenderCommandEncoder> enc=[cb renderCommandEncoderWithDescriptor:pass]; [enc setRenderPipelineState:m_pipeline]; [enc setDepthStencilState:m_depthState];
    FMath::Matrix4 vp=FMath::Multiply(camera.GetViewMatrix(),camera.GetProjectionMatrix((float)m_width/(float)m_height));
    Uniforms u{}; u.key=scene.keyLightDirectionIntensity; u.keyColor=scene.keyLightColor; u.fill=scene.fillLightDirectionIntensity; u.fillColor=scene.fillLightColor;
    std::vector<FcEngine::Core::PointLight> lights; scene.CollectPointLights(lights,playMode?elapsedSeconds:0);
    for(size_t i=0;i<3;++i){ if(i<lights.size()){const auto& l=lights[i];u.pointPosition[i]={l.position.x,l.position.y,l.position.z,l.intensity};u.pointColor[i]={l.color.x,l.color.y,l.color.z,l.radius};}else{u.pointPosition[i]={0,0,0,0};u.pointColor[i]={0,0,0,1};} }
    for(const auto& item:queue.items){ size_t idx=(size_t)item.model; if(idx>=5||!m_meshes[idx])continue; u.world=item.world; u.mvp=FMath::Multiply(item.world,vp); u.cameraPosition={camera.position.x,camera.position.y,camera.position.z,1.0f}; u.tint=item.tint; u.material=item.material; [enc setVertexBuffer:m_meshes[idx] offset:0 atIndex:0]; [enc setVertexBytes:&u length:sizeof(u) atIndex:1]; [enc setFragmentBytes:&u length:sizeof(u) atIndex:1]; [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:m_vertexCounts[idx]]; }
    [enc endEncoding]; [cb commit]; [cb waitUntilCompleted];
}
