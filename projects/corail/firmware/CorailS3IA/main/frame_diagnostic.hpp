#pragma once
// Compile uniquement avec CORAIL_FRAME_DIAGNOSTIC=ON. Aucun geste simule.
#include <cstdio>
#include <inttypes.h>
#include "esp_camera.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "dl_image_process.hpp"

namespace corail_diagnostic {
constexpr uint16_t THUMB_WIDTH = 80, THUMB_HEIGHT = 60;
constexpr size_t THUMB_BYTES = size_t(THUMB_WIDTH) * THUMB_HEIGHT * 3;

// Exactement 300 lignes de 64 caracteres pour 14400 octets, sans padding.
inline bool write_base64(const uint8_t *bytes, size_t count)
{
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (count % 3 != 0) return false;
    char line[64];
    size_t used = 0, lines = 0;
    for (size_t i = 0; i < count; i += 3) {
        const uint32_t value = (uint32_t(bytes[i]) << 16) | (uint32_t(bytes[i + 1]) << 8) | bytes[i + 2];
        line[used++] = alphabet[(value >> 18) & 63];
        line[used++] = alphabet[(value >> 12) & 63];
        line[used++] = alphabet[(value >> 6) & 63];
        line[used++] = alphabet[value & 63];
        if (used == sizeof(line)) {
            if (fwrite(line, 1, used, stdout) != used || fputc('\n', stdout) == EOF) return false;
            used = 0;
            if (++lines % 16 == 0) vTaskDelay(1);
        }
    }
    if (used && (fwrite(line, 1, used, stdout) != used || fputc('\n', stdout) == EOF)) return false;
    return true;
}

inline bool capture_once()
{
    printf("\nFRAME_DIAG_START mode=temporary uart1=NONE source=GC0308_RGB565\n");
    fflush(stdout);
    // Chauffe/exposition : laisser passer quelques vraies images.
    for (unsigned i = 0; i < 4; ++i) {
        camera_fb_t *warm = esp_camera_fb_get();
        if (warm) esp_camera_fb_return(warm);
        vTaskDelay(pdMS_TO_TICKS(60));
    }
    camera_fb_t *frame = esp_camera_fb_get();
    if (!frame) {
        printf("FRAME_DIAG_ERROR reason=no_frame\n");
        fflush(stdout);
        return false;
    }
    if (!frame->buf || frame->format != PIXFORMAT_RGB565 || frame->width != 320 ||
        frame->height != 240 || frame->len != 320 * 240 * 2) {
        printf("FRAME_DIAG_ERROR reason=invalid_frame format=%d width=%u height=%u bytes=%u\n",
               int(frame->format), unsigned(frame->width), unsigned(frame->height), unsigned(frame->len));
        esp_camera_fb_return(frame);
        fflush(stdout);
        return false;
    }
    auto *thumb = static_cast<uint8_t *>(heap_caps_aligned_alloc(16, THUMB_BYTES,
                                                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!thumb) {
        esp_camera_fb_return(frame);
        printf("FRAME_DIAG_ERROR reason=thumbnail_allocation\n");
        fflush(stdout);
        return false;
    }

    const int64_t captured_at = int64_t(frame->timestamp.tv_sec) * 1000000 + frame->timestamp.tv_usec;
    const dl::image::img_t destination = {thumb, THUMB_WIDTH, THUMB_HEIGHT,
                                        dl::image::DL_IMAGE_PIX_TYPE_RGB888};
    dl::image::ImageTransformer converter;
    bool ok = true;
    // Eviter les logs camera intercalaires dans les blocs base64. L'UART1
    // independant continue de fonctionner; on ne masque pas ses transmissions.
    fflush(stdout);
    const esp_log_level_t previous_level = esp_log_level_get("*");
    esp_log_level_set("*", ESP_LOG_NONE);
    for (unsigned interpretation = 0; interpretation < 2; ++interpretation) {
        const char *name = interpretation == 0 ? "BE" : "LE";
        const auto format = interpretation == 0 ? dl::image::DL_IMAGE_PIX_TYPE_RGB565BE :
                                                  dl::image::DL_IMAGE_PIX_TYPE_RGB565LE;
        const dl::image::img_t source = {frame->buf, 320, 240, format};
        const esp_err_t error = converter.set_src_img(source).set_dst_img(destination).transform();
        if (error != ESP_OK) {
            printf("FRAME_DIAG_ERROR reason=conversion interpretation=%s error=%d\n", name, int(error));
            ok = false;
            break;
        }
        printf("FRAME_BEGIN %s width=80 height=60 bytes=14400 base64=19200 source_width=320 source_height=240 source_bytes=153600 captured_us=%" PRId64 "\n",
               name, captured_at);
        ok = write_base64(thumb, THUMB_BYTES);
        printf("FRAME_END %s\n", name);
        fflush(stdout);
        if (!ok) break;
    }
    esp_log_level_set("*", previous_level);
    // Les deux interpretations viennent strictement du MEME framebuffer.
    esp_camera_fb_return(frame);
    heap_caps_free(thumb);
    printf("FRAME_DIAG_DONE status=%s resume=production\n", ok ? "OK" : "ERROR");
    fflush(stdout);
    return ok;
}
} // namespace corail_diagnostic
