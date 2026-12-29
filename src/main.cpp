#include "display.h"
#include "auto_pumps.h"
#include "elegantota.h"
#include "enow.h"
#include "lora.h"

extern void setup_settings();
extern void fill_widgets();

void setup()
{
  Serial.begin(115200);
  delay(500); // Короткая задержка для готовности последовательного порта
  setup_settings();
  if (!setup_display())
  {
    Serial.println("Display setup failed");
    while (true)
      delay(1000);
  }
  fill_widgets();
  esp_now_setup();
  pump_setup();
  //lora_setup();
}

void loop()
{
  ota_loop();
  // После lv_deinit() обращаться к LVGL нельзя: на время обновления
  // пропускаем отрисовку и логику полива. OTA-сервер обслуживается выше.
  if (ota_active)
    return;
  loop_display();
  // После запуска точки доступа ESP-NOW уже освобождён, поэтому до начала
  // обновления нельзя выполнять логику полива, обращающуюся к сети.
  if (ota_mode)
    return;
  pump_loop();
  //lora_loop();
}
