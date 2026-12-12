/*
 * Frame capture: per-backend framebuffer readback + PNG encode (D7/D8).
 * Native desktop backends read back here; the Emscripten build captures
 * via canvas.toDataURL in platform.c instead (native readPixels crashes
 * headless shells with SwiftShader).
 */
#include "platform/capture.h"
#include "platform/backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static void flip_rows(uint8_t *px, int w, int h) {
    const int stride = w * 4;
    uint8_t *row = malloc((size_t)stride);
    if (!row) {
        return;
    }
    for (int y = 0; y < h / 2; y++) {
        uint8_t *a = px + (size_t)y * stride;
        uint8_t *b = px + (size_t)(h - 1 - y) * stride;
        memcpy(row, a, (size_t)stride);
        memcpy(a, b, (size_t)stride);
        memcpy(b, row, (size_t)stride);
    }
    free(row);
}

#if defined(SOKOL_GLCORE)

#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include "sokol_app.h" /* sapp_width/height */

int efx_capture_read_rgba(uint8_t **out_pixels, int *out_w, int *out_h) {
    int w = sapp_width();
    int h = sapp_height();
    uint8_t *px = malloc((size_t)w * h * 4);
    if (!px) {
        return -1;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glFinish();
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    flip_rows(px, w, h);
    *out_pixels = px;
    *out_w = w;
    *out_h = h;
    return 0;
}

#elif defined(SOKOL_D3D11)

#include <initguid.h>
#include <d3d11.h>
#include <dxgi.h>
#include "sokol_app.h"

int efx_capture_read_rgba(uint8_t **out_pixels, int *out_w, int *out_h) {
    int w = sapp_width();
    int h = sapp_height();
    sapp_environment env = sapp_get_environment();
    ID3D11Device *dev = (ID3D11Device *)env.d3d11.device;
    ID3D11DeviceContext *ctx = (ID3D11DeviceContext *)env.d3d11.device_context;
    IDXGISwapChain *sc = (IDXGISwapChain *)sapp_d3d11_get_swap_chain();
    if (!dev || !ctx || !sc) {
        return -1;
    }
    ID3D11Texture2D *back = NULL;
    HRESULT hr = sc->lpVtbl->GetBuffer(sc, 0, &IID_ID3D11Texture2D, (void **)&back);
    if (FAILED(hr)) {
        fprintf(stderr, "capture: GetBuffer failed hr=0x%08lx\n", (unsigned long)hr); fflush(stderr);
        return -1;
    }
    D3D11_TEXTURE2D_DESC bd;
    back->lpVtbl->GetDesc(back, &bd);
    D3D11_TEXTURE2D_DESC sd = bd;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.BindFlags = 0;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    sd.MipLevels = 1;
    sd.ArraySize = 1;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    ID3D11Texture2D *staging = NULL;
    if (FAILED(dev->lpVtbl->CreateTexture2D(dev, &sd, NULL, &staging))) {
        fprintf(stderr, "capture: CreateTexture2D staging failed\n"); fflush(stderr);
        back->lpVtbl->Release(back);
        return -1;
    }
    ctx->lpVtbl->CopyResource(ctx, (ID3D11Resource *)staging, (ID3D11Resource *)back);
    D3D11_MAPPED_SUBRESOURCE map;
    if (FAILED(ctx->lpVtbl->Map(ctx, (ID3D11Resource *)staging, 0, D3D11_MAP_READ, 0, &map))) {
        fprintf(stderr, "capture: Map failed\n"); fflush(stderr);
        staging->lpVtbl->Release(staging);
        back->lpVtbl->Release(back);
        return -1;
    }
    uint8_t *px = malloc((size_t)w * h * 4);
    for (int y = 0; y < h && px; y++) {
        const uint8_t *src = (const uint8_t *)map.pData + (size_t)y * map.RowPitch;
        uint8_t *dst = px + (size_t)y * w * 4;
        for (int x = 0; x < w; x++) {
            dst[x * 4 + 0] = src[x * 4 + 2]; /* BGRA -> RGBA */
            dst[x * 4 + 1] = src[x * 4 + 1];
            dst[x * 4 + 2] = src[x * 4 + 0];
            dst[x * 4 + 3] = src[x * 4 + 3];
        }
    }
    ctx->lpVtbl->Unmap(ctx, (ID3D11Resource *)staging, 0);
    staging->lpVtbl->Release(staging);
    back->lpVtbl->Release(back);
    if (!px) {
        return -1;
    }
    *out_pixels = px;
    *out_w = w;
    *out_h = h;
    return 0;
}

#elif defined(SOKOL_METAL)

#include <Metal/Metal.h>
#include "sokol_app.h"
#include "sokol_gfx.h"

/* set by platform.c when it creates the injected capture texture; the
   capture pass renders into this texture instead of the swapchain */
static id<MTLTexture> g_capture_tex;

void efx_capture_metal_set_texture(void *tex) {
    g_capture_tex = (__bridge id<MTLTexture>)tex;
}

/* blit the injected capture texture so the CPU can read it */
int efx_capture_read_rgba(uint8_t **out_pixels, int *out_w, int *out_h) {
    if (!g_capture_tex) {
        return -1;
    }
    id<MTLDevice> dev = (__bridge id<MTLDevice>)sapp_get_environment().metal.device;
    if (!dev) {
        return -1;
    }
    /* B2: the blit must be ordered after the render passes that produced the
       capture frame. sokol commits those on its own queue; a fresh queue has
       no ordering relationship (Metal only orders command buffers within one
       queue), which races the readback and can return a blank or partially
       written texture. Use the queue sokol itself uses and commit the blit
       after the frame's passes. */
    id<MTLCommandQueue> q = (__bridge id<MTLCommandQueue>)sg_mtl_command_queue();
    if (!q) {
        return -1;
    }
    int w = (int)g_capture_tex.width;
    int h = (int)g_capture_tex.height;
    id<MTLCommandBuffer> cb = [q commandBuffer];
    id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
    [blit synchronizeResource:g_capture_tex];
    [blit endEncoding];
    [cb commit];
    [cb waitUntilCompleted];
    uint8_t *px = malloc((size_t)w * h * 4);
    if (!px) {
        return -1;
    }
    [g_capture_tex getBytes:px bytesPerRow:(NSUInteger)w * 4
                 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];
    /* MTLPixelFormatBGRA8Unorm: swizzle BGRA -> RGBA, top-down */
    for (int y = 0; y < h; y++) {
        uint8_t *row = px + (size_t)y * w * 4;
        for (int x = 0; x < w; x++) {
            uint8_t b = row[x * 4 + 0];
            row[x * 4 + 0] = row[x * 4 + 2];
            row[x * 4 + 2] = b;
        }
    }
    *out_pixels = px;
    *out_w = w;
    *out_h = h;
    return 0;
}

#else

int efx_capture_read_rgba(uint8_t **out_pixels, int *out_w, int *out_h) {
    (void)out_pixels; (void)out_w; (void)out_h;
    return -1;
}

#endif

static long efx_capture_pid(void) {
#if defined(_WIN32)
    return (long)GetCurrentProcessId();
#else
    return (long)getpid();
#endif
}

/* Complete-or-absent PNG output: encode in memory, write a sibling temporary
 * file, then atomically replace the destination. A failed or interrupted run
 * never leaves a truncated PNG at the requested path. */
int efx_capture_write_png(const char *path, int w, int h, const uint8_t *rgba) {
    if (!path || !rgba || w <= 0 || h <= 0) {
        return -1;
    }
    int len = 0;
    unsigned char *png = stbi_write_png_to_mem(rgba, w * 4, w, h, 4, &len);
    if (!png || len <= 0) {
        free(png);
        return -1;
    }

    size_t tmp_len = strlen(path) + 32;
    char *tmp = malloc(tmp_len);
    if (!tmp) {
        free(png);
        return -1;
    }
    snprintf(tmp, tmp_len, "%s.tmp.%ld", path, efx_capture_pid());

    FILE *f = fopen(tmp, "wb");
    if (!f) {
        free(png);
        free(tmp);
        return -1;
    }
    int ok = fwrite(png, 1, (size_t)len, f) == (size_t)len;
    if (ok) {
        ok = fflush(f) == 0;
    }
#if !defined(_WIN32)
    if (ok) {
        (void)fsync(fileno(f)); /* durability; close still flushes */
    }
#endif
    if (fclose(f) != 0) {
        ok = 0;
    }
    free(png);
    if (!ok) {
        remove(tmp);
        free(tmp);
        return -1;
    }

    int result = 0;
#if defined(_WIN32)
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) {
        result = -1;
    }
#else
    if (rename(tmp, path) != 0) {
        result = -1;
    }
#endif
    if (result != 0) {
        remove(tmp);
    }
    free(tmp);
    return result;
}
