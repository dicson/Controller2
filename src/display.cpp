#include "display.h"
#include "log.h"
#include <Arduino.h>

#include <LovyanGFX.hpp>
#include <lgfx_user/LGFX_Sunton_ESP32-8048S070.h>

LGFX lcd;

lv_display_t *disp;
static lv_color_t *disp_draw_buf;

uint32_t millis_cb(void)
{
    return millis();
}

// --- Плавная подсветка ------------------------------------------------
// Яркость меняется шагами BL_STEP раз в BL_PERIOD_MS миллисекунд, поэтому
// ни setup(), ни loop_display() не блокируются на время перехода.
static int16_t bl_now = 0;  // фактическая яркость 0..255
static int16_t bl_want = 0; // целевая яркость 0..255
static uint32_t bl_last_ms = 0;

static constexpr uint8_t BL_STEP = 8;
static constexpr uint8_t BL_PERIOD_MS = 8;

void display_set_brightness(uint8_t value)
{
    bl_want = value;
}

uint8_t display_get_brightness(void)
{
    return (uint8_t)bl_now;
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

    int16_t diff = bl_want - bl_now;
    bl_now += (diff > 0) ? (diff < BL_STEP ? diff : BL_STEP)
                         : (diff > -BL_STEP ? diff : -BL_STEP);
    lcd.setBrightness((uint8_t)bl_now);
}

void my_disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint32_t w = lv_area_get_width(area);
    uint32_t h = lv_area_get_height(area);

    // Быстрая пересылка кадра через LovyanGFX.
    // pushImageDMA() читает буфер асинхронно, поэтому дожидаемся завершения
    // передачи: иначе LVGL успеет перерисовать кадр во время работы DMA.
    lcd.pushImageDMA(area->x1, area->y1, w, h, (uint16_t *)px_map);
    lcd.waitDMA();

    lv_display_flush_ready(disp);
}

void my_touchpad_read(lv_indev_t *indev, lv_indev_data_t *data)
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

void setup_display()
{
    Serial.println("Initializing display...");
    // Получаем указатель на панель и её шину
    auto panel = lcd.getPanel();
    auto bus = (lgfx::Bus_RGB *)panel->getBus();
    // Читаем конфигурацию шины
    auto cfg = bus->config();
    // Меняем частоту (например, снижаем до 9 МГц для стабильности или поднимаем до 80 МГц)
    cfg.freq_write = 8000000;
    // Записываем конфигурацию обратно
    bus->config(cfg);

    lcd.setBrightness(0);
    lcd.init();
    lcd.setRotation(ROTATION);
    lcd.setSwapBytes(true);

    lv_init();
    lv_tick_set_cb(millis_cb);

    // Основной статический пул LVGL в DRAM (LV_MEM_SIZE) почти полностью
    // занят виджетами экранов. Добавляем запасной пул в PSRAM, чтобы
    // хватало памяти на обновления интерфейса и временные объекты отрисовки.
    constexpr size_t LV_PSRAM_POOL_SIZE = 256 * 1024;
    void *lv_psram_pool = heap_caps_aligned_alloc(64, LV_PSRAM_POOL_SIZE, MALLOC_CAP_SPIRAM);
    if (lv_psram_pool == nullptr || lv_mem_add_pool(lv_psram_pool, LV_PSRAM_POOL_SIZE) == nullptr)
        Serial.println("Failed to add LVGL PSRAM pool!");
    else
        Serial.println("LVGL PSRAM pool ready.");

    uint32_t screenWidth = lcd.width();
    uint32_t screenHeight = lcd.height();

    // Расчет фиксированного размера буфера (в байтах)
    uint32_t bufSizeInBytes = screenWidth * screenHeight * sizeof(lv_color_t);

    disp_draw_buf = (lv_color_t *)heap_caps_aligned_alloc(64, bufSizeInBytes, MALLOC_CAP_SPIRAM);
    if (!disp_draw_buf)
    {
        Serial.println("Failed to allocate display buffer!");
        return;
    }

    disp = lv_display_create(screenWidth, screenHeight);
    lv_display_set_flush_cb(disp, my_disp_flush);
    lv_display_set_buffers(disp, disp_draw_buf, NULL, bufSizeInBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, my_touchpad_read);
    Serial.println("Display setup complete.");

    ui_init();
    lv_timer_handler(); // Принудительная отрисовка первого кадра

    // Плавное включение подсветки тем же контроллером, что и в loop_display().
    // Ограничение по времени — страховка от бесконечного цикла при сбое.
    display_set_brightness(GFX_BL_VALUE);
    uint32_t fade_start = millis();
    while (bl_now != bl_want && millis() - fade_start < 400)
    {
        bl_update();
        delay(2);
    }
}

void revert_display()
{
    if (ROTATION == 0)
    {
        lcd.setRotation(2);
        ROTATION = 2;
    }
    else
    {
        lcd.setRotation(0);
        ROTATION = 0;
    }
}

void loop_display()
{
    uint32_t time_till_next = lv_timer_handler();
    bl_update();                                    // шаг плавного изменения яркости
    log_screen_tick();                              // обновление открытого экрана журнала
    delay(time_till_next > 5 ? 5 : time_till_next); // Не блокируем процессоры длинными delay

    // Плавное гашение: контроллер сам доведёт яркость до нуля
    if (lv_display_get_inactive_time(disp) > GFX_BL_TIME * 1000)
        display_set_brightness(0);
}
