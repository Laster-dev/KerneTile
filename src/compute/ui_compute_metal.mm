#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <dispatch/dispatch.h>

#include "kernetile/core/log.hpp"
#include "ui_compute.hpp"
#include "ui_compute_shader.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace kernetile::compute {
namespace {

struct alignas(16) MetalFrameUniform {
    uint32_t extent[2]{};
    uint32_t tile_count{0};
    uint32_t groups_x{0};
    uint32_t clip_count{0};
    uint32_t mica_enabled{0};
    uint32_t render_flags{0};
    uint32_t pad1{0};
    uint32_t mica_grid[16]{};
};
static_assert(sizeof(MetalFrameUniform) == 96, "MetalFrameUniform must be 96 bytes");

constexpr size_t kFramesInFlight = 3;

class MetalBackend final : public Backend {
public:
    ~MetalBackend() override {
        // Wait for all in-flight command buffers before releasing resources
        if (m_inflight_sem) {
            for (size_t i = 0; i < kFramesInFlight; ++i) {
                dispatch_semaphore_wait(m_inflight_sem, DISPATCH_TIME_FOREVER);
            }
            for (size_t i = 0; i < kFramesInFlight; ++i) {
                dispatch_semaphore_signal(m_inflight_sem);
            }
        }
        CAMetalLayer* layer = m_layer;
        if (layer) {
            if ([NSThread isMainThread]) {
                layer.hidden = YES;
            } else {
                dispatch_async(dispatch_get_main_queue(), ^{
                    layer.hidden = YES;
                });
            }
        }
    }

    bool setup(void* window, void* display) {
        if (!window && !display) return false;

        m_device = MTLCreateSystemDefaultDevice();
        if (!m_device) {
            KT_LOG_INFO("KerneTile Metal: no Metal GPU device available, falling back to CPU rasterizer.");
            return false;
        }

        m_queue = [m_device newCommandQueue];
        if (!m_queue) return false;

        NSError* err = nil;
        NSString* src = [[NSString alloc] initWithBytes:shader_source
                                                 length:std::strlen(shader_source)
                                               encoding:NSUTF8StringEncoding];
        MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
        id<MTLLibrary> lib = [m_device newLibraryWithSource:src options:opts error:&err];
        if (!lib) {
            KT_LOG_WARN("KerneTile Metal shader compile failed: %s",
                        err ? [[err localizedDescription] UTF8String] : "unknown");
            return false;
        }

        id<MTLFunction> compose_fn = [lib newFunctionWithName:@"compose"];
        id<MTLFunction> blur_h_fn = [lib newFunctionWithName:@"blur_h"];
        id<MTLFunction> blur_v_fn = [lib newFunctionWithName:@"blur_v"];
        id<MTLFunction> vs_fn = [lib newFunctionWithName:@"fullscreen"];
        id<MTLFunction> ps_fn = [lib newFunctionWithName:@"present"];
        if (!compose_fn || !blur_h_fn || !blur_v_fn || !vs_fn || !ps_fn) {
            return false;
        }

        m_compose_pso = [m_device newComputePipelineStateWithFunction:compose_fn error:&err];
        m_blur_h_pso = [m_device newComputePipelineStateWithFunction:blur_h_fn error:&err];
        m_blur_v_pso = [m_device newComputePipelineStateWithFunction:blur_v_fn error:&err];
        if (!m_compose_pso || !m_blur_h_pso || !m_blur_v_pso) {
            KT_LOG_WARN("KerneTile Metal compute pipeline error: %s",
                        err ? [[err localizedDescription] UTF8String] : "unknown");
            return false;
        }

        MTLRenderPipelineDescriptor* rpd = [[MTLRenderPipelineDescriptor alloc] init];
        rpd.vertexFunction = vs_fn;
        rpd.fragmentFunction = ps_fn;
        rpd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
        m_present_pso = [m_device newRenderPipelineStateWithDescriptor:rpd error:&err];
        if (!m_present_pso) {
            KT_LOG_WARN("KerneTile Metal render pipeline error: %s",
                        err ? [[err localizedDescription] UTF8String] : "unknown");
            return false;
        }

        MTLSamplerDescriptor* sd = [[MTLSamplerDescriptor alloc] init];
        sd.minFilter = MTLSamplerMinMagFilterLinear;
        sd.magFilter = MTLSamplerMinMagFilterLinear;
        sd.sAddressMode = MTLSamplerAddressModeClampToEdge;
        sd.tAddressMode = MTLSamplerAddressModeClampToEdge;
        m_sampler = [m_device newSamplerStateWithDescriptor:sd];
        if (!m_sampler) return false;

        if (display) {
            m_layer = (__bridge CAMetalLayer*)display;
        } else if (window) {
            id obj = (__bridge id)window;
            NSView* view = nil;
            if ([obj isKindOfClass:[NSWindow class]]) {
                view = [(NSWindow*)obj contentView];
            } else if ([obj isKindOfClass:[NSView class]]) {
                view = (NSView*)obj;
            }
            if (view) {
                if (!view.wantsLayer) {
                    view.wantsLayer = YES;
                }
                if ([view.layer isKindOfClass:[CAMetalLayer class]]) {
                    m_layer = (CAMetalLayer*)view.layer;
                } else {
                    CAMetalLayer* ml = [CAMetalLayer layer];
                    ml.frame = view.bounds;
                    ml.autoresizingMask = kCALayerWidthSizable | kCALayerHeightSizable;
                    [view.layer addSublayer:ml];
                    m_layer = ml;
                }
            }
        }
        if (!m_layer) return false;

        m_layer.device = m_device;
        m_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        m_layer.framebufferOnly = YES;
        m_layer.displaySyncEnabled = YES;

        m_inflight_sem = dispatch_semaphore_create(kFramesInFlight);

        MTLTextureDescriptor* dummy_desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                            width:1
                                                                                           height:1
                                                                                        mipmapped:NO];
        dummy_desc.usage = MTLTextureUsageShaderRead;
        dummy_desc.storageMode = MTLStorageModeShared;
        m_dummy_tex = [m_device newTextureWithDescriptor:dummy_desc];
        if (!m_dummy_tex) return false;
        const uint32_t zero_px = 0;
        [m_dummy_tex replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:&zero_px bytesPerRow:4];

        m_ready = true;
        KT_LOG_INFO("KerneTile Metal GPU compute pipeline active (%s).",
                    [[m_device name] UTF8String]);
        return true;
    }

    bool ready() const noexcept override {
        return m_ready;
    }

    bool submit(const Frame& frame) override {
        if (!m_ready || !m_layer || frame.width == 0 || frame.height == 0) {
            return false;
        }

        @autoreleasepool {
            dispatch_semaphore_wait(m_inflight_sem, DISPATCH_TIME_FOREVER);

            const size_t slot_idx = m_frame_slot;
            m_frame_slot = (m_frame_slot + 1) % kFramesInFlight;

            if (m_layer.hidden) {
                m_layer.hidden = NO;
            }
            const CGSize target_sz = CGSizeMake(static_cast<CGFloat>(frame.width),
                                                static_cast<CGFloat>(frame.height));
            if (m_layer.drawableSize.width != target_sz.width ||
                m_layer.drawableSize.height != target_sz.height) {
                m_layer.drawableSize = target_sz;
            }

            if (!ensure_output_textures(frame.width, frame.height)) {
                dispatch_semaphore_signal(m_inflight_sem);
                return false;
            }
            id<CAMetalDrawable> drawable = [m_layer nextDrawable];
            if (!drawable) {
                dispatch_semaphore_signal(m_inflight_sem);
                return false;
            }

            id<MTLCommandBuffer> cmd = [m_queue commandBuffer];
            if (!cmd) {
                dispatch_semaphore_signal(m_inflight_sem);
                return false;
            }
            upload_r8_atlas(cmd, slot_idx, frame);
            upload_rgba8_atlas(cmd, slot_idx, frame);

            uint32_t backdrop_split = 0xFFFFFFFFu;
            for (uint32_t i = 0; i < static_cast<uint32_t>(frame.primitives.size()); ++i) {
                if ((frame.primitives[i].flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0) {
                    backdrop_split = i;
                    break;
                }
            }

            const uint32_t tile_count = static_cast<uint32_t>(frame.tiles.size());
            if (tile_count > 0) {
                const uint32_t groups_x = std::min(tile_count, 1024u);
                const uint32_t groups_y = (tile_count + groups_x - 1u) / groups_x;

                id<MTLBuffer> prim_buf = upload_buffer(slot_idx, 0, std::as_bytes(frame.primitives), 80);
                id<MTLBuffer> idx_buf = upload_buffer(slot_idx, 1, std::as_bytes(frame.indices), 4);
                id<MTLBuffer> tile_buf = upload_buffer(slot_idx, 2, std::as_bytes(frame.tiles), 16);
                id<MTLBuffer> clip_buf = upload_buffer(slot_idx, 3, std::as_bytes(frame.clips), 32);

                MetalFrameUniform uniform{};
                uniform.extent[0] = frame.width;
                uniform.extent[1] = frame.height;
                uniform.tile_count = tile_count;
                uniform.groups_x = groups_x;
                uniform.clip_count = static_cast<uint32_t>(frame.clips.size());
                uniform.mica_enabled = frame.mica_enabled ? 1u : 0u;
                uniform.render_flags = frame.render_flags;
                std::memcpy(uniform.mica_grid, frame.mica_grid.data(), sizeof(uniform.mica_grid));

                id<MTLTexture> atlas_tex = m_atlas_tex ? m_atlas_tex : m_dummy_tex;
                id<MTLTexture> color_tex = m_color_atlas_tex ? m_color_atlas_tex : m_dummy_tex;

                if (backdrop_split == 0xFFFFFFFFu) {
                    uniform.pad1 = 0u;
                    id<MTLComputeCommandEncoder> ce = [cmd computeCommandEncoder];
                    [ce setComputePipelineState:m_compose_pso];
                    [ce setBuffer:prim_buf offset:0 atIndex:0];
                    [ce setBuffer:idx_buf offset:0 atIndex:1];
                    [ce setBuffer:tile_buf offset:0 atIndex:2];
                    [ce setBuffer:clip_buf offset:0 atIndex:3];
                    [ce setBytes:&uniform length:sizeof(uniform) atIndex:4];
                    [ce setTexture:atlas_tex atIndex:0];
                    [ce setTexture:m_output_tex atIndex:1];
                    [ce setTexture:color_tex atIndex:2];
                    [ce setTexture:m_dummy_tex atIndex:3];
                    [ce setTexture:m_dummy_tex atIndex:4];
                    [ce setSamplerState:m_sampler atIndex:0];
                    [ce dispatchThreadgroups:MTLSizeMake(groups_x, groups_y, 1)
                       threadsPerThreadgroup:MTLSizeMake(16, 16, 1)];
                    [ce endEncoding];
                } else if (ensure_backdrop_textures(frame.width, frame.height)) {
                    // Pass 1: main scene into m_scene_tex
                    uniform.pad1 = (1u << 28u) | (backdrop_split & 0x0FFFFFFFu);
                    {
                        id<MTLComputeCommandEncoder> ce = [cmd computeCommandEncoder];
                        [ce setComputePipelineState:m_compose_pso];
                        [ce setBuffer:prim_buf offset:0 atIndex:0];
                        [ce setBuffer:idx_buf offset:0 atIndex:1];
                        [ce setBuffer:tile_buf offset:0 atIndex:2];
                        [ce setBuffer:clip_buf offset:0 atIndex:3];
                        [ce setBytes:&uniform length:sizeof(uniform) atIndex:4];
                        [ce setTexture:atlas_tex atIndex:0];
                        [ce setTexture:m_scene_tex atIndex:1];
                        [ce setTexture:color_tex atIndex:2];
                        [ce setTexture:m_dummy_tex atIndex:3];
                        [ce setTexture:m_dummy_tex atIndex:4];
                        [ce setSamplerState:m_sampler atIndex:0];
                        [ce dispatchThreadgroups:MTLSizeMake(groups_x, groups_y, 1)
                           threadsPerThreadgroup:MTLSizeMake(16, 16, 1)];
                        [ce endEncoding];
                    }

                    // Pass 2: 2x separable 1/4-res Gaussian blur
                    const uint32_t bw = std::max(1u, (frame.width + 3u) >> 2u);
                    const uint32_t bh = std::max(1u, (frame.height + 3u) >> 2u);
                    const uint32_t b_gx = (bw + 15u) / 16u;
                    const uint32_t b_gy = (bh + 15u) / 16u;
                    auto run_blur = [&](id<MTLComputePipelineState> pso, id<MTLTexture> src, id<MTLTexture> dst) {
                        id<MTLComputeCommandEncoder> ce = [cmd computeCommandEncoder];
                        [ce setComputePipelineState:pso];
                        [ce setTexture:src atIndex:0];
                        [ce setTexture:dst atIndex:1];
                        [ce setSamplerState:m_sampler atIndex:0];
                        [ce dispatchThreadgroups:MTLSizeMake(b_gx, b_gy, 1)
                           threadsPerThreadgroup:MTLSizeMake(16, 16, 1)];
                        [ce endEncoding];
                    };
                    run_blur(m_blur_h_pso, m_scene_tex, m_blur_a_tex);
                    run_blur(m_blur_v_pso, m_blur_a_tex, m_blur_b_tex);
                    run_blur(m_blur_h_pso, m_blur_b_tex, m_blur_a_tex);
                    run_blur(m_blur_v_pso, m_blur_a_tex, m_blur_b_tex);

                    // Pass 3: composite foreground over blurred backdrop
                    uniform.pad1 = (2u << 28u) | (backdrop_split & 0x0FFFFFFFu);
                    {
                        id<MTLComputeCommandEncoder> ce = [cmd computeCommandEncoder];
                        [ce setComputePipelineState:m_compose_pso];
                        [ce setBuffer:prim_buf offset:0 atIndex:0];
                        [ce setBuffer:idx_buf offset:0 atIndex:1];
                        [ce setBuffer:tile_buf offset:0 atIndex:2];
                        [ce setBuffer:clip_buf offset:0 atIndex:3];
                        [ce setBytes:&uniform length:sizeof(uniform) atIndex:4];
                        [ce setTexture:atlas_tex atIndex:0];
                        [ce setTexture:m_output_tex atIndex:1];
                        [ce setTexture:color_tex atIndex:2];
                        [ce setTexture:m_scene_tex atIndex:3];
                        [ce setTexture:m_blur_b_tex atIndex:4];
                        [ce setSamplerState:m_sampler atIndex:0];
                        [ce dispatchThreadgroups:MTLSizeMake(groups_x, groups_y, 1)
                           threadsPerThreadgroup:MTLSizeMake(16, 16, 1)];
                        [ce endEncoding];
                    }
                }
            }

            MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.colorAttachments[0].texture = drawable.texture;
            rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            rp.colorAttachments[0].storeAction = MTLStoreActionStore;

            id<MTLRenderCommandEncoder> re = [cmd renderCommandEncoderWithDescriptor:rp];
            [re setRenderPipelineState:m_present_pso];
            [re setFragmentTexture:m_output_tex atIndex:0];
            [re drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [re endEncoding];

            dispatch_semaphore_t sem = m_inflight_sem;
            [cmd addCompletedHandler:^(id<MTLCommandBuffer>) {
                dispatch_semaphore_signal(sem);
            }];
            [cmd presentDrawable:drawable];
            [cmd commit];
            return true;
        }
    }

    void invalidate_device_objects() override {
        m_output_tex = nil;
        m_scene_tex = nil;
        m_blur_a_tex = nil;
        m_blur_b_tex = nil;
        m_width = 0;
        m_height = 0;
    }

private:
    id<MTLBuffer> upload_buffer(size_t frame_slot, size_t buf_slot, std::span<const std::byte> bytes, size_t min_bytes) {
        const size_t required = std::max(min_bytes, bytes.size());
        id<MTLBuffer> buf = m_slot_buffers[frame_slot][buf_slot];
        if (!buf || buf.length < required) {
            const size_t alloc_sz = buf ? std::max(required, static_cast<size_t>(buf.length) * 2u) : required;
            buf = [m_device newBufferWithLength:alloc_sz options:MTLResourceStorageModeShared];
            m_slot_buffers[frame_slot][buf_slot] = buf;
        }
        if (buf && !bytes.empty()) {
            std::memcpy(buf.contents, bytes.data(), bytes.size());
        }
        return buf;
    }

    bool ensure_output_textures(uint32_t w, uint32_t h) {
        if (m_output_tex && m_width == w && m_height == h) {
            return true;
        }
        m_width = w;
        m_height = h;
        m_scene_tex = nil;
        m_blur_a_tex = nil;
        m_blur_b_tex = nil;

        MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                      width:w
                                                                                     height:h
                                                                                  mipmapped:NO];
        desc.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
        desc.storageMode = MTLStorageModePrivate;
        m_output_tex = [m_device newTextureWithDescriptor:desc];
        return m_output_tex != nil;
    }

    bool ensure_backdrop_textures(uint32_t w, uint32_t h) {
        if (!m_scene_tex) {
            MTLTextureDescriptor* sd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                        width:w
                                                                                       height:h
                                                                                    mipmapped:NO];
            sd.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
            sd.storageMode = MTLStorageModePrivate;
            m_scene_tex = [m_device newTextureWithDescriptor:sd];
        }
        if (!m_blur_a_tex || !m_blur_b_tex) {
            const uint32_t bw = std::max(1u, (w + 3u) >> 2u);
            const uint32_t bh = std::max(1u, (h + 3u) >> 2u);
            MTLTextureDescriptor* bd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                        width:bw
                                                                                       height:bh
                                                                                    mipmapped:NO];
            bd.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
            bd.storageMode = MTLStorageModePrivate;
            m_blur_a_tex = [m_device newTextureWithDescriptor:bd];
            m_blur_b_tex = [m_device newTextureWithDescriptor:bd];
        }
        return m_scene_tex && m_blur_a_tex && m_blur_b_tex;
    }

    void upload_r8_atlas(id<MTLCommandBuffer> cmd, size_t slot_idx, const Frame& frame) {
        if (frame.atlas.empty() || frame.atlas_width == 0 || frame.atlas_height == 0) return;
        const bool recreate = !m_atlas_tex || m_atlas_w != frame.atlas_width || m_atlas_h != frame.atlas_height;
        if (recreate) {
            MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
                                                                                          width:frame.atlas_width
                                                                                         height:frame.atlas_height
                                                                                      mipmapped:NO];
            desc.usage = MTLTextureUsageShaderRead;
            desc.storageMode = MTLStorageModePrivate;
            m_atlas_tex = [m_device newTextureWithDescriptor:desc];
            m_atlas_w = frame.atlas_width;
            m_atlas_h = frame.atlas_height;
        }
        if (!m_atlas_tex) return;
        const atlas::RectU32 full{0, 0, frame.atlas_width, frame.atlas_height};
        const auto rects = recreate ? std::span(&full, 1) : frame.atlas_updates;
        if (rects.empty()) return;

        size_t total = 0;
        for (const auto& rect : rects) {
            if (rect.w == 0 || rect.h == 0 ||
                rect.x + rect.w > frame.atlas_width || rect.y + rect.h > frame.atlas_height) continue;
            total += static_cast<size_t>(rect.w) * rect.h;
            if (rect.x == 0 && rect.y == 0 && rect.w == frame.atlas_width && rect.h == frame.atlas_height) break;
        }
        if (total == 0) return;
        id<MTLBuffer> stage = ensure_staging_buffer(slot_idx, 4, total);
        if (!stage) return;
        auto* dst_bytes = static_cast<uint8_t*>([stage contents]);
        id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
        size_t offset = 0;
        for (const auto& rect : rects) {
            if (rect.w == 0 || rect.h == 0 ||
                rect.x + rect.w > frame.atlas_width || rect.y + rect.h > frame.atlas_height) continue;
            for (uint32_t row = 0; row < rect.h; ++row) {
                const uint8_t* src = frame.atlas.data() + static_cast<size_t>(rect.y + row) * frame.atlas_width + rect.x;
                std::memcpy(dst_bytes + offset + static_cast<size_t>(row) * rect.w, src, rect.w);
            }
            [blit copyFromBuffer:stage
                    sourceOffset:offset
               sourceBytesPerRow:rect.w
             sourceBytesPerImage:static_cast<NSUInteger>(rect.w) * rect.h
                      sourceSize:MTLSizeMake(rect.w, rect.h, 1)
                       toTexture:m_atlas_tex
                destinationSlice:0
                destinationLevel:0
               destinationOrigin:MTLOriginMake(rect.x, rect.y, 0)];
            offset += static_cast<size_t>(rect.w) * rect.h;
            if (rect.x == 0 && rect.y == 0 && rect.w == frame.atlas_width && rect.h == frame.atlas_height) break;
        }
        [blit endEncoding];
    }

    void upload_rgba8_atlas(id<MTLCommandBuffer> cmd, size_t slot_idx, const Frame& frame) {
        if (frame.color_atlas.empty() || frame.color_atlas_width == 0 || frame.color_atlas_height == 0) return;
        const bool recreate = !m_color_atlas_tex ||
                              m_color_atlas_w != frame.color_atlas_width ||
                              m_color_atlas_h != frame.color_atlas_height;
        if (recreate) {
            MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                          width:frame.color_atlas_width
                                                                                         height:frame.color_atlas_height
                                                                                      mipmapped:NO];
            desc.usage = MTLTextureUsageShaderRead;
            desc.storageMode = MTLStorageModePrivate;
            m_color_atlas_tex = [m_device newTextureWithDescriptor:desc];
            m_color_atlas_w = frame.color_atlas_width;
            m_color_atlas_h = frame.color_atlas_height;
        }
        if (!m_color_atlas_tex) return;
        const atlas::RectU32 full{0, 0, frame.color_atlas_width, frame.color_atlas_height};
        const auto rects = recreate ? std::span(&full, 1) : frame.color_atlas_updates;
        if (rects.empty()) return;

        size_t total = 0;
        for (const auto& rect : rects) {
            if (rect.w == 0 || rect.h == 0 ||
                rect.x + rect.w > frame.color_atlas_width || rect.y + rect.h > frame.color_atlas_height) continue;
            total += static_cast<size_t>(rect.w) * rect.h * 4u;
            if (rect.x == 0 && rect.y == 0 && rect.w == frame.color_atlas_width && rect.h == frame.color_atlas_height) break;
        }
        if (total == 0) return;
        id<MTLBuffer> stage = ensure_staging_buffer(slot_idx, 5, total);
        if (!stage) return;
        auto* dst_bytes = static_cast<uint8_t*>([stage contents]);
        id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
        size_t offset = 0;
        for (const auto& rect : rects) {
            if (rect.w == 0 || rect.h == 0 ||
                rect.x + rect.w > frame.color_atlas_width || rect.y + rect.h > frame.color_atlas_height) continue;
            const size_t row_bytes = static_cast<size_t>(rect.w) * 4u;
            for (uint32_t row = 0; row < rect.h; ++row) {
                const uint8_t* src = frame.color_atlas.data() +
                    (static_cast<size_t>(rect.y + row) * frame.color_atlas_width + rect.x) * 4u;
                std::memcpy(dst_bytes + offset + static_cast<size_t>(row) * row_bytes, src, row_bytes);
            }
            [blit copyFromBuffer:stage
                    sourceOffset:offset
               sourceBytesPerRow:row_bytes
             sourceBytesPerImage:row_bytes * rect.h
                      sourceSize:MTLSizeMake(rect.w, rect.h, 1)
                       toTexture:m_color_atlas_tex
                destinationSlice:0
                destinationLevel:0
               destinationOrigin:MTLOriginMake(rect.x, rect.y, 0)];
            offset += row_bytes * rect.h;
            if (rect.x == 0 && rect.y == 0 && rect.w == frame.color_atlas_width && rect.h == frame.color_atlas_height) break;
        }
        [blit endEncoding];
    }

    id<MTLBuffer> ensure_staging_buffer(size_t slot_idx, size_t buf_idx, size_t size) {
        id<MTLBuffer> buf = m_slot_buffers[slot_idx][buf_idx];
        if (!buf || [buf length] < size) {
            const size_t cap = std::max<size_t>(4096u, (size + 4095u) & ~size_t(4095u));
            buf = [m_device newBufferWithLength:cap options:MTLResourceStorageModeShared];
            m_slot_buffers[slot_idx][buf_idx] = buf;
        }
        return buf;
    }

    id<MTLDevice> m_device{nil};
    id<MTLCommandQueue> m_queue{nil};
    id<MTLComputePipelineState> m_compose_pso{nil};
    id<MTLComputePipelineState> m_blur_h_pso{nil};
    id<MTLComputePipelineState> m_blur_v_pso{nil};
    id<MTLRenderPipelineState> m_present_pso{nil};
    id<MTLSamplerState> m_sampler{nil};
    CAMetalLayer* m_layer{nil};

    id<MTLTexture> m_dummy_tex{nil};
    id<MTLTexture> m_atlas_tex{nil};
    id<MTLTexture> m_color_atlas_tex{nil};
    id<MTLTexture> m_output_tex{nil};
    id<MTLTexture> m_scene_tex{nil};
    id<MTLTexture> m_blur_a_tex{nil};
    id<MTLTexture> m_blur_b_tex{nil};

    std::array<std::array<id<MTLBuffer>, 6>, kFramesInFlight> m_slot_buffers{};
    dispatch_semaphore_t m_inflight_sem{nil};
    size_t m_frame_slot{0};

    uint32_t m_atlas_w{0};
    uint32_t m_atlas_h{0};
    uint32_t m_color_atlas_w{0};
    uint32_t m_color_atlas_h{0};
    uint32_t m_width{0};
    uint32_t m_height{0};
    bool m_ready{false};
};

} // namespace

std::unique_ptr<Backend> create(void* window, void* display, bool) {
    if (!window && !display) return nullptr;
    auto backend = std::make_unique<MetalBackend>();
    if (backend->setup(window, display)) {
        return backend;
    }
    return nullptr;
}

std::unique_ptr<Backend> create_external_d3d12(const ExternalD3D12Target&) { return nullptr; }
std::unique_ptr<Backend> create_external_d3d11(const ExternalD3D11Target&) { return nullptr; }
std::unique_ptr<Backend> create_external_d3d9(const ExternalD3D9Target&) { return nullptr; }

} // namespace kernetile::compute

#endif // defined(__APPLE__)
