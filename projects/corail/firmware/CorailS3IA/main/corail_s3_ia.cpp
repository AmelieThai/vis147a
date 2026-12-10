// Freenove ESP32-S3 WROOM CAM v1.2, 8 MB flash / 8 MB OPI PSRAM.
// IA locale réelle : TinyGestureSSD pretrained QAT, paume/poing, sans réseau.
#include <cstdio>
#include <inttypes.h>
#include <cstring>
#include <memory>
#include <new>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

#include "driver/uart.h"
#include "esp_camera.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "dl_image_process.hpp"
#include "dl_model_base.hpp"
#include "tiny_gesture.hpp"
#include "input_rotation.hpp"
#include "snapshot_protocol.hpp"
#if defined(CORAIL_FRAME_DIAGNOSTIC) && CORAIL_FRAME_DIAGNOSTIC
#include "frame_diagnostic.hpp"
#endif

#if !CONFIG_IDF_TARGET_ESP32S3
#error "CorailS3IA exige la cible ESP32-S3."
#endif

namespace {
constexpr char TAG[] = "CORAIL_S3_IA";
constexpr uart_port_t LINK_UART = UART_NUM_1;
constexpr int LINK_TX = 1, LINK_RX = 14, LINK_BAUD = 115200;
constexpr int FRAME_WIDTH = 320, FRAME_HEIGHT = 240;
constexpr size_t RGB565_FRAME_BYTES = FRAME_WIDTH * FRAME_HEIGHT * 2;
constexpr size_t RGB888_FRAME_BYTES = FRAME_WIDTH * FRAME_HEIGHT * 3;
constexpr uint32_t SEND_INTERVAL_MS = 250;
constexpr size_t REQUIRED_PSRAM = 8 * 1024 * 1024;
constexpr size_t MIN_FREE_PSRAM = 2 * 1024 * 1024;

using corail::Gesture;
extern const uint8_t gesture_model_start[] asm("_binary_gesture_ssdlite_qat_espdl_start");
extern const uint8_t gesture_model_end[] asm("_binary_gesture_ssdlite_qat_espdl_end");
corail::Bilinear128 resize_plan;
struct Result {
    Gesture gesture = Gesture::NONE;
    int score = 0;
    int64_t captured_at = 0;
};
portMUX_TYPE result_lock = portMUX_INITIALIZER_UNLOCKED;
Result last_result;
SemaphoreHandle_t link_send_mutex = nullptr;
bool snapshot_exporting = false; // protected by result_lock, like last_result
static_assert(corail::snapshot::IMAGE_BYTES == corail::INPUT_ELEMENTS);
corail::snapshot::CommandParser snapshot_parser;
bool snapshot_console_ready = false, snapshot_pending = false;
unsigned snapshot_requests = 0;
struct SnapshotCapture {
    int8_t *data = nullptr; // only allocated after an explicit SNAP command
    unsigned id = 0;
    int64_t captured_at = 0;
    bool copied = false;
    corail::Classification classification;
};

void set_snapshot_exporting(bool active)
{
    // Serialize state change with the entire UART write. A sender which read
    // an old gesture cannot resume after export activation and emit that value.
    xSemaphoreTake(link_send_mutex, portMAX_DELAY);
    portENTER_CRITICAL(&result_lock);
    snapshot_exporting = active;
    last_result = {}; // never replay the pre-export gesture afterwards
    portEXIT_CRITICAL(&result_lock);
    xSemaphoreGive(link_send_mutex);
}

void start_snapshot_console()
{
    // ESP-IDF5.5.2 console VFS forwards fcntl/read to the configured UART0.
    // No extra UART0 driver or blocking stdio FILE read is installed.
    const int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    snapshot_console_ready = flags >= 0 && fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) == 0;
    if (snapshot_console_ready)
        ESP_LOGI(TAG, "SNAP_READY command=SNAP newline_required=1 max_requests=%u automatic=0 payload_base64_max=65536", corail::snapshot::MAX_REQUESTS);
    else ESP_LOGW(TAG, "SNAP_DISABLED stdin nonblocking unavailable errno=%d", errno);
}

void poll_snapshot_console()
{
    if (!snapshot_console_ready) return;
    unsigned char bytes[corail::snapshot::MAX_POLL_BYTES];
    const ssize_t count = read(STDIN_FILENO, bytes, sizeof(bytes));
    if (count < 0) {
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            snapshot_console_ready = false;
            ESP_LOGW(TAG, "SNAP_DISABLED read errno=%d", errno);
        }
        return;
    }
    bool bad = false, busy = false;
    for (ssize_t i = 0; i < count; ++i) {
        const auto event = snapshot_parser.feed(bytes[i]);
        if (event == corail::snapshot::Command::SNAP) {
            if (snapshot_pending || snapshot_requests >= corail::snapshot::MAX_REQUESTS) busy = true;
            else {
                snapshot_pending = true; ++snapshot_requests;
                std::printf("SNAP_ACCEPTED id=%u next_fresh_model_input=1\n", snapshot_requests);
            }
        } else if (event != corail::snapshot::Command::NONE) bad = true;
    }
    // At most one accepted request and one error line per bounded read.
    if (busy) std::printf("SNAP_BUSY_OR_LIMIT max_requests=%u\n", corail::snapshot::MAX_REQUESTS);
    if (bad) std::printf("SNAP_BAD_COMMAND expected=SNAP line_max=15\n");
}

void discard_commands_during_export()
{
    // Drop burst commands received while busy, never queue another image.
    // Bounded to128bytes; do not let a continuous input flood block inference.
    unsigned char bytes[corail::snapshot::MAX_POLL_BYTES];
    if (snapshot_console_ready) for (unsigned i = 0; i < 2; ++i) {
        if (read(STDIN_FILENO, bytes, sizeof(bytes)) <= 0) break;
    }
    snapshot_parser.reset();
}

void export_snapshot(const SnapshotCapture &capture)
{
    const uint32_t crc = corail::snapshot::image_crc32(capture.data);
    constexpr unsigned lines = corail::snapshot::IMAGE_BYTES / corail::snapshot::CHUNK_BYTES;
    std::printf("SNAP_BEGIN id=%u width=128 height=128 channels=RGB888 source=MODEL_INT8_DEQUANT "
                "input_exp=-7 rotation_cw_degrees=%d dequant=clip_round_q255div128 raw_bytes=%u base64_bytes=%u lines=%u "
                "captured_us=%" PRId64 " category=%s probability=%.6f crc32=%08" PRIx32 "\n",
                capture.id, corail::MODEL_INPUT_ROTATION_CW_DEGREES,
                unsigned(corail::snapshot::IMAGE_BYTES), unsigned(corail::snapshot::BASE64_BYTES),
                lines, capture.captured_at, corail::category_name(capture.classification.category),
                double(capture.classification.probability), crc);
    uint8_t rgb[corail::snapshot::CHUNK_BYTES];
    char encoded[corail::snapshot::CHUNK_BYTES / 3 * 4 + 1];
    for (unsigned line = 0; line < lines; ++line) {
        const std::size_t start = line * corail::snapshot::CHUNK_BYTES;
        for (std::size_t i = 0; i < sizeof(rgb); ++i)
            rgb[i] = corail::snapshot::dequantize(capture.data[start + i]);
        if (corail::snapshot::base64(rgb, sizeof(rgb), encoded, sizeof(encoded)) != sizeof(encoded) - 1) {
            std::printf("SNAP_ERROR id=%u reason=base64\n", capture.id);
            return;
        }
        std::printf("SNAP_DATA id=%u seq=%u b64=%s\n", capture.id, line, encoded);
        // Allow idle/watchdog and UART1 to run during the~6second UART0 dump.
        if ((line + 1) % 16 == 0) vTaskDelay(1);
    }
    std::printf("SNAP_END id=%u lines=%u raw_bytes=%u base64_bytes=%u crc32=%08" PRIx32 "\n",
                capture.id, lines, unsigned(corail::snapshot::IMAGE_BYTES),
                unsigned(corail::snapshot::BASE64_BYTES), crc);
    std::fflush(stdout);
}


void publish_result(Gesture gesture = Gesture::NONE, int score = 0, int64_t captured_at = 0)
{
    if (!captured_at) captured_at = esp_timer_get_time();
    if (gesture == Gesture::NONE) score = 0;
    portENTER_CRITICAL(&result_lock);
    last_result = {gesture, score, captured_at};
    portEXIT_CRITICAL(&result_lock);
}

// Indépendant du calcul : une image ancienne ne maintient pas un geste actif.
// En cas de reset/blocage global, le timeout de 2 s du WROVER prend le relais.
void link_sender(void *)
{
    TickType_t next_wake = xTaskGetTickCount();
    while (true) {
        Result snapshot;
        bool exporting;
        xSemaphoreTake(link_send_mutex, portMAX_DELAY);
        portENTER_CRITICAL(&result_lock);
        snapshot = last_result;
        exporting = snapshot_exporting;
        portEXIT_CRITICAL(&result_lock);
        if (exporting || !corail::fresh(snapshot.captured_at, esp_timer_get_time())) {
            snapshot = {};
        }
        char message[32];
        const int length = snprintf(message, sizeof(message), "G,%s,%d\n",
                                    corail::gesture_name(snapshot.gesture), snapshot.score);
        uart_write_bytes(LINK_UART, message, length);
        xSemaphoreGive(link_send_mutex);
        vTaskDelayUntil(&next_wake, pdMS_TO_TICKS(SEND_INTERVAL_MS));
    }
}

bool start_link()
{
    uart_config_t config = {};
    config.baud_rate = LINK_BAUD;
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    config.source_clk = UART_SCLK_DEFAULT;
    esp_err_t error = uart_param_config(LINK_UART, &config);
    if (error == ESP_OK) error = uart_set_pin(LINK_UART, LINK_TX, LINK_RX,
                                             UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (error == ESP_OK) error = uart_driver_install(LINK_UART, 256, 0, 0, nullptr, 0);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "UART1 impossible: %s", esp_err_to_name(error));
        return false;
    }
    link_send_mutex = xSemaphoreCreateMutex();
    if (!link_send_mutex) {
        uart_write_bytes(LINK_UART, "G,NONE,0\n", 9);
        ESP_LOGE(TAG, "Memoire insuffisante pour le mutex UART");
        return false;
    }
    if (xTaskCreate(link_sender, "corail_tx", 3072, nullptr, 5, nullptr) != pdPASS) {
        vSemaphoreDelete(link_send_mutex);
        link_send_mutex = nullptr;
        uart_write_bytes(LINK_UART, "G,NONE,0\n", 9);
        ESP_LOGE(TAG, "Memoire insuffisante pour la tache UART");
        return false;
    }
    ESP_LOGI(TAG, "UART1 TX%d RX%d 115200 8N1; neutre jusqu'au premier resultat", LINK_TX, LINK_RX);
    return true;
}

void report_memory()
{
    ESP_LOGI(TAG, "MEM psram_total=%u psram_free=%u internal_free=%u internal_max_block=%u",
             unsigned(esp_psram_get_size()),
             unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
}

// Cet état conserve l'envoi NONE. Ne pas réessayer les allocations en boucle.
[[noreturn]] void neutral_forever(const char *reason)
{
    publish_result();
    ESP_LOGE(TAG, "ETAT NEUTRE: %s", reason);
    while (true) {
        report_memory();
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}

bool start_camera()
{
    camera_config_t config = {};
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;
    config.pin_d0 = 11; config.pin_d1 = 9; config.pin_d2 = 8; config.pin_d3 = 10;
    config.pin_d4 = 12; config.pin_d5 = 18; config.pin_d6 = 17; config.pin_d7 = 16;
    config.pin_xclk = 15;
    config.pin_pclk = 13;
    config.pin_vsync = 6;
    config.pin_href = 7;
    config.pin_sccb_sda = 4;
    config.pin_sccb_scl = 5;
    config.pin_pwdn = -1;
    config.pin_reset = -1;
    config.xclk_freq_hz = 10000000;
    // GC0308 réellement détecté sur le montage : ce capteur n'émet pas de JPEG.
    config.pixel_format = PIXFORMAT_RGB565;
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 14;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    const esp_err_t error = esp_camera_init(&config);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Camera: %s", esp_err_to_name(error));
        return false;
    }
    sensor_t *sensor = esp_camera_sensor_get();
    ESP_LOGI(TAG, "CAMERA RGB565 QVGA XCLK=10MHz pid=0x%04x source_bytes=%u rgb_bytes=%u",
             sensor ? sensor->id.PID : 0, unsigned(RGB565_FRAME_BYTES), unsigned(RGB888_FRAME_BYTES));
    vTaskDelay(pdMS_TO_TICKS(300));
    return true;
}

// Les données de test hôte ne sont jamais incluses dans ce chemin caméra.
bool recognize_frame(dl::Model &model, dl::TensorBase &input, dl::TensorBase &classes,
                     dl::image::ImageTransformer &converter, const dl::image::img_t &rgb,
                     uint8_t *resize_scratch, SnapshotCapture *snapshot = nullptr)
{
    // Jeter le framebuffer tamponné avant de demander une nouvelle acquisition.
    camera_fb_t *previous = esp_camera_fb_get();
    if (previous) esp_camera_fb_return(previous);
    camera_fb_t *frame = esp_camera_fb_get();
    if (!frame) {
        publish_result();
        ESP_LOGW(TAG, "Capture vide: NONE");
        return false;
    }
    const int64_t captured_at = int64_t(frame->timestamp.tv_sec) * 1000000 + frame->timestamp.tv_usec;
    const int64_t now = esp_timer_get_time();
    if (frame->format != PIXFORMAT_RGB565 || frame->width != FRAME_WIDTH ||
        frame->height != FRAME_HEIGHT || frame->len != RGB565_FRAME_BYTES || !frame->buf ||
        frame->timestamp.tv_sec < 0 || frame->timestamp.tv_usec < 0 ||
        frame->timestamp.tv_usec >= 1000000 || !corail::fresh(captured_at, now)) {
        esp_camera_fb_return(frame);
        publish_result();
        ESP_LOGW(TAG, "Image/horodatage inattendu ou perime: NONE");
        return false;
    }
    // Le GC0308 émet RGB565 MSB d'abord; conserver R,G,B, jamais B,G,R.
    const dl::image::img_t source = {frame->buf, FRAME_WIDTH, FRAME_HEIGHT,
                                   dl::image::DL_IMAGE_PIX_TYPE_RGB565BE};
    const esp_err_t conversion = converter.set_src_img(source).set_dst_img(rgb).transform();
    esp_camera_fb_return(frame); // rendu sur chaque chemin AVANT l'inférence
    if (conversion != ESP_OK) {
        publish_result();
        ESP_LOGW(TAG, "Conversion RGB565BE vers RGB888: %s; NONE", esp_err_to_name(conversion));
        return false;
    }
    const int64_t preprocess_start = esp_timer_get_time();
    if (!resize_plan.transform(static_cast<const uint8_t *>(rgb.data), RGB888_FRAME_BYTES,
                               input.get_element_ptr<int8_t>(), input.get_size(),
                               resize_scratch, corail::RESIZE_SCRATCH_BYTES) ||
        !corail::fresh(captured_at, esp_timer_get_time())) {
        publish_result();
        ESP_LOGW(TAG, "Pretraitement invalide ou image perimee: NONE");
        return false;
    }
    if (!corail::rotate_model_input_cw(input.get_element_ptr<int8_t>(), input.get_size(),
                                     corail::MODEL_SIDE, corail::MODEL_SIDE, corail::MODEL_CHANNELS)) {
        publish_result();
        ESP_LOGW(TAG, "Rotation d'entree invalide: NONE");
        return false;
    }
    if (snapshot && snapshot->data) {
        // Copy BEFORE run(): the model memory manager may reuse its input.
        memcpy(snapshot->data, input.get_element_ptr<int8_t>(), corail::snapshot::IMAGE_BYTES);
        snapshot->captured_at = captured_at;
        snapshot->copied = true;
    }
    const int64_t start = esp_timer_get_time();
    model.run(model.get_inputs());
    const int64_t inference_end = esp_timer_get_time();
    const auto result = corail::classify_logits(classes.get_element_ptr<int8_t>(),
                                               classes.get_size(), classes.get_exponent());
    if (snapshot) snapshot->classification = result;
    const bool current = corail::fresh(captured_at, esp_timer_get_time());
    if (result.valid && current) publish_result(result.gesture, result.score, captured_at);
    else publish_result();
    ESP_LOGI(TAG, "IA categorie=%s geste=%s score=%d probabilite=%.4f pre_ms=%" PRId64
             " calcul_ms=%" PRId64 " age_image_ms=%" PRId64 " frais=%u",
             corail::category_name(result.category),
             current && result.valid ? corail::gesture_name(result.gesture) : "NONE",
             current && result.valid ? result.score : 0, double(result.probability),
             (start - preprocess_start) / 1000, (inference_end - start) / 1000,
             (esp_timer_get_time() - captured_at) / 1000, unsigned(current));
    return result.valid;
}
} // namespace

extern "C" void app_main()
{
    ESP_LOGI(TAG, "CORAIL_S3_IA 3.0.2 PAUME_POING TinyGestureSSD QAT1.0 RGB565 GC0308 ESP-DL3.3.14; rotation_cw=%d reseau=0",
             corail::MODEL_INPUT_ROTATION_CW_DEGREES);
    if (!start_link()) neutral_forever("UART non disponible; WROVER doit rester neutre par timeout");
    report_memory();
    if (!esp_psram_is_initialized() || esp_psram_get_size() < REQUIRED_PSRAM)
        neutral_forever("8 MB OPI PSRAM requis; verifier module/configuration avant usage");
    if (!resize_plan.init()) neutral_forever("initialisation du filtre bilineaire impossible");
    if (!start_camera()) neutral_forever("initialisation camera impossible");
    void *rgb_data = heap_caps_aligned_alloc(16, RGB888_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    auto *scratch = static_cast<uint8_t *>(heap_caps_aligned_alloc(
        16, corail::RESIZE_SCRATCH_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    const size_t model_size = gesture_model_end - gesture_model_start;
    auto *model_data = static_cast<uint8_t *>(heap_caps_aligned_alloc(
        32, model_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    std::unique_ptr<dl::Model> model;
    auto cleanup = [&]() {
        model.reset(); // le modèle doit mourir AVANT le blob dont il dépend
        heap_caps_free(model_data);
        heap_caps_free(scratch);
        heap_caps_free(rgb_data);
        esp_camera_deinit();
    };
    if (!rgb_data || !scratch || !model_data || model_size != 658464 ||
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < MIN_FREE_PSRAM) {
        cleanup();
        neutral_forever("tampons RGB/redimensionnement/modele ou PSRAM libre insuffisants");
    }
    memcpy(model_data, gesture_model_start, model_size);
    model.reset(new (std::nothrow) dl::Model(reinterpret_cast<const char *>(model_data),
        fbs::MODEL_LOCATION_IN_FLASH_RODATA, 0, dl::MEMORY_MANAGER_GREEDY));
    dl::TensorBase *input = nullptr, *classes = nullptr, *locations = nullptr;
    if (model && model->get_inputs().size() == 1) input = model->get_inputs().begin()->second;
    if (model) for (const auto &entry : model->get_outputs()) {
        auto *tensor = entry.second;
        if (tensor->get_shape() == std::vector<int>({1, 128, 7})) classes = tensor;
        if (tensor->get_shape() == std::vector<int>({1, 128, 4})) locations = tensor;
    }
    if (!input || !classes || !locations || input->get_shape() != std::vector<int>({1, 128, 128, 3}) ||
        input->get_dtype() != dl::DATA_TYPE_INT8 || input->get_exponent() != -7 ||
        classes->get_dtype() != dl::DATA_TYPE_INT8 || classes->get_exponent() != -3 ||
        locations->get_dtype() != dl::DATA_TYPE_INT8 || locations->get_exponent() != -3 ||
        !input->get_element_ptr() || !classes->get_element_ptr()) {
        cleanup();
        neutral_forever("contrat TinyGestureSSD invalide: NHWC int8 -7 / classes128x7 -3 / loc128x4 -3");
    }
    // Les boîtes ne classent pas le geste; seule la tête neuronale le fait.
    // Le modèle auteur suppose UNE main; il ne compte pas les mains présentes.
    ESP_LOGI(TAG, "MODELE pret bytes=%u input=1x128x128x3 int8 exp=-7 cls=1x128x7 exp=-3 seuil=0.60; une main requise",
             unsigned(model_size));
    report_memory();
    const dl::image::img_t rgb = {rgb_data, FRAME_WIDTH, FRAME_HEIGHT, dl::image::DL_IMAGE_PIX_TYPE_RGB888};
    dl::image::ImageTransformer converter;
    unsigned consecutive_errors = 0;
    int64_t next_memory_report = 0;
    start_snapshot_console();
    while (true) {
        const int64_t loop_start = esp_timer_get_time();
        poll_snapshot_console();
        SnapshotCapture capture;
        if (snapshot_pending) {
            snapshot_pending = false;
            capture.id = snapshot_requests;
            capture.data = static_cast<int8_t *>(heap_caps_aligned_alloc(
                16, corail::snapshot::IMAGE_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
            if (capture.data) set_snapshot_exporting(true);
            else std::printf("SNAP_ERROR id=%u reason=psram_allocation\n", capture.id);
        }
        const bool frame_ok = recognize_frame(*model, *input, *classes, converter, rgb, scratch,
                                               capture.data ? &capture : nullptr);
        if (capture.data) {
            if (capture.copied) export_snapshot(capture);
            else std::printf("SNAP_ERROR id=%u reason=capture_or_preprocess\n", capture.id);
            heap_caps_free(capture.data);
            set_snapshot_exporting(false); // clears result; next frame must be fresh
            discard_commands_during_export();
        }
        if (frame_ok) consecutive_errors = 0;
        else if (++consecutive_errors >= 5) {
            cleanup();
            neutral_forever("5 erreurs capture/pretraitement consecutives; redemarrer apres verification");
        }
        if (esp_timer_get_time() >= next_memory_report) {
            report_memory();
            next_memory_report = esp_timer_get_time() + 5000000;
        }
        const int64_t elapsed_ms = (esp_timer_get_time() - loop_start) / 1000;
        vTaskDelay(pdMS_TO_TICKS(elapsed_ms < 250 ? 250 - elapsed_ms : 1));
    }
}
