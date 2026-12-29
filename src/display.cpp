#include "display.h"
#include "constants.h"
#include "log.h"
#include <Arduino.h>

#include <LovyanGFX.hpp>
#include <lgfx_user/LGFX_Sunton_ESP32-8048S070.h>

static LGFX lcd;
static lv_display_t *display_handle = nullptr;
static lv_color_t *disp_draw_buf = nullptr;

static constexpr uint32_t RGB_BUS_FREQ_HZ = 8000000;
static constexpr uint32_t DISPLAY_BUFFER_ALIGNMENT = 64;
static constexpr uint32_t BL_FADE_TIMEOUT_MS = 400;
static constexpr uint32_t BL_FADE_POLL_MS = 2;
static constexpr uint32_t DISPLAY_LOOP_MAX_DELAY_MS = 5;

static uint32_t millis_cb(void)
{
    return millis();
}

// --- Плавная подсветка ------------------------------------------------
// Яркость меняется шагами BL_STEP раз в BL_PERIOD_MS миллисекунд, поэтому
// ни setup(), ни loop_display() не блокируются на время перехода.
static int16_t bl_now = 0;  // фактическая яркость 0..255
static int16_t bl_want = 0; // целевая яркость 0..255
static uint32_t bl_last_ms = 0;

static constexpr int16_t BL_STEP = 8;
static constexpr uint32_t BL_PERIOD_MS = 8;

void display_set_brightness(uint8_t value)
{
    bl_want = value;
}

// Один шаг перехода к целевой яркости (вызывается из setup_display и loop_display).
static void bl_update()
{
    if (bl_now == bl_want)
        return;

    uint32_t now = millis();
    if (now - bl_last_ms < BL_PERIOD_MS)
        return;
    bl_last_ms = now;

    const int16_t diff = bl_want - bl_now;
    if (diff > -BL_STEP && diff < BL_STEP)
        bl_now = bl_want;
    else
        bl_now += (diff > 0) ? BL_STEP : -BL_STEP;
    lcd.setBrightness((uint8_t)bl_now);
}

static void my_disp_flush(lv_display_t *display, const lv_area_t *area, uint8_t *px_map)
{
    uint32_t w = lv_area_get_width(area);
    uint32_t h = lv_area_get_height(area);

    // Быстрая пересылка кадра через LovyanGFX.
    // pushImageDMA() читает буфер асинхронно, поэтому дожидаемся завершения
    // передачи: иначе LVGL успеет перерисовать кадр во время работы DMA.
    lcd.pushImageDMA(area->x1, area->y1, w, h, (uint16_t *)px_map);
    lcd.waitDMA();

    lv_display_flush_ready(display);
}

static void my_touchpad_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    int16_t x, y;
    if (lcd.getTouch(&x, &y))
    {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = x;
        data->point.y = y;

        // Экран погашен по таймауту. Проверяем целевую яркость, а не текущую:
        // при плавном появлении lcd.getBrightness() ещё не равно нулю,
        // иначе первый же шаг перехода снова включал бы подсветку.
        if (bl_want == 0)
        {
            display_set_brightness(GFX_BL_VALUE);
            lv_indev_wait_release(indev);
        }
    }
    else
    {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void configure_rgb_bus()
{
    auto panel = lcd.getPanel();
    auto bus = (lgfx::Bus_RGB *)panel->getBus();
    auto cfg = bus->config();
    // Пониженная частота шины повышает стабильность вывода изображения.
    cfg.freq_write = RGB_BUS_FREQ_HZ;
    bus->config(cfg);
}

static void add_lvgl_psram_pool()
{
    // Основной статический пул LVGL в DRAM (LV_MEM_SIZE) почти полностью
    // занят виджетами экранов. Добавляем запасной пул в PSRAM, чтобы
    // хватало памяти на обновления интерфейса и временные объекты отрисовки.
    constexpr size_t LV_PSRAM_POOL_SIZE = 256 * 1024;
    void *lv_psram_pool = heap_caps_aligned_alloc(DISPLAY_BUFFER_ALIGNMENT, LV_PSRAM_POOL_SIZE, MALLOC_CAP_SPIRAM);
    if (lv_psram_pool == nullptr)
    {
        Serial.println("Failed to add LVGL PSRAM pool!");
        return;
    }
    if (lv_mem_add_pool(lv_psram_pool, LV_PSRAM_POOL_SIZE) == nullptr)
    {
        heap_caps_free(lv_psram_pool);
        Serial.println("Failed to add LVGL PSRAM pool!");
        return;
    }
    Serial.println("LVGL PSRAM pool ready.");
}

static bool setup_lvgl_display()
{
    const uint32_t screen_width = lcd.width();
    const uint32_t screen_height = lcd.height();
    const uint32_t buf_size_bytes = screen_width * screen_height * sizeof(lv_color_t);

    disp_draw_buf = (lv_color_t *)heap_caps_aligned_alloc(DISPLAY_BUFFER_ALIGNMENT, buf_size_bytes, MALLOC_CAP_SPIRAM);
    if (disp_draw_buf == nullptr)
    {
        Serial.println("Failed to allocate display buffer!");
        return false;
    }

    display_handle = lv_display_create(screen_width, screen_height);
    lv_display_set_flush_cb(display_handle, my_disp_flush);
    lv_display_set_buffers(display_handle, disp_draw_buf, NULL, buf_size_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, my_touchpad_read);
    return true;
}

static void fade_in_backlight()
{
    // Плавное включение подсветки тем же контроллером, что и в loop_display().
    // Ограничение по времени — страховка от бесконечного цикла при сбое.
    display_set_brightness(GFX_BL_VALUE);
    uint32_t fade_start = millis();
    while (bl_now != bl_want && millis() - fade_start < BL_FADE_TIMEOUT_MS)
    {
        bl_update();
        delay(BL_FADE_POLL_MS);
    }
}

bool setup_display()
{
    Serial.println("Initializing display...");
    configure_rgb_bus();

    lcd.setBrightness(0);
    lcd.init();
    lcd.setRotation(ROTATION);
    lcd.setSwapBytes(true);

    lv_init();
    lv_tick_set_cb(millis_cb);
    add_lvgl_psram_pool();

    if (!setup_lvgl_display())
        return false;

    Serial.println("Display setup complete.");

    ui_init();
    lv_timer_handler(); // Принудительная отрисовка первого кадра
    fade_in_backlight();
    return true;
}

void revert_display()
{
    ROTATION = (ROTATION == 0) ? 2 : 0;
    lcd.setRotation(ROTATION);
}

void loop_display()
{
    uint32_t time_till_next = lv_timer_handler();
    bl_update();       // шаг плавного изменения яркости
    log_screen_tick(); // обновление открытого экрана журнала
    delay(time_till_next > DISPLAY_LOOP_MAX_DELAY_MS ? DISPLAY_LOOP_MAX_DELAY_MS : time_till_next);

    // Плавное гашение: контроллер сам доведёт яркость до нуля
    if (lv_display_get_inactive_time(display_handle) > GFX_BL_TIME * MS_PER_SECOND)
        display_set_brightness(0);
}
