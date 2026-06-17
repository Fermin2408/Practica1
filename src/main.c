#include <stdio.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"

#include "esp_adc/adc_oneshot.h"

#include "esp_timer.h"
#include "esp_system.h"
#include "esp_freertos_hooks.h"

#define LED_PIN GPIO_NUM_2
#define BTN_PIN GPIO_NUM_0

#define ADC_CHANNEL ADC_CHANNEL_6
#define ADC_MAX 4095.0f

volatile bool modoRapido = true;
volatile bool sensorActivo = false;
volatile int64_t tiempoInicioLento = 0;

adc_oneshot_unit_handle_t adc1_handle;

TaskHandle_t hBlink = NULL;
TaskHandle_t hButton = NULL;
TaskHandle_t hSensor = NULL;
TaskHandle_t hTimeout = NULL;
TaskHandle_t hMonitor = NULL;

void vTaskBlink(void *pvParameters)
{
    while (1)
    {
        gpio_set_level(LED_PIN, 1);

        if (modoRapido)
        {
            printf("[LED_R] ON\n");
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        else
        {
            printf("[LED_L] ON\n");
            vTaskDelay(pdMS_TO_TICKS(500));
        }

        gpio_set_level(LED_PIN, 0);

        if (modoRapido)
        {
            printf("[LED_R] OFF\n");
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        else
        {
            printf("[LED_L] OFF\n");
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}

void vTaskButton(void *pvParameters)
{
    int estadoAnterior = 1;

    while (1)
    {
        int estadoActual = gpio_get_level(BTN_PIN);

        if (estadoAnterior == 1 && estadoActual == 0)
        {
            modoRapido = false;
            sensorActivo = true;
            tiempoInicioLento = esp_timer_get_time();

            printf("[MON] *** BOTON PRESIONADO ***\n");
            printf("[MON] Modo LENTO activado por 5 segundos\n");
        }

        estadoAnterior = estadoActual;

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void vTaskSensor(void *pvParameters)
{
    while (1)
    {
        if (sensorActivo)
        {
            int adcRaw = 0;

            adc_oneshot_read(
                adc1_handle,
                ADC_CHANNEL,
                &adcRaw
            );

            float voltaje =
                (adcRaw * 3.3f) / ADC_MAX;

            printf(
                "[SENS] ADC raw: %d Voltaje: %.2f V\n",
                adcRaw,
                voltaje
            );

            vTaskDelay(pdMS_TO_TICKS(300));
        }
        else
        {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void vTaskTimeout(void *pvParameters)
{
    while (1)
    {
        if (!modoRapido)
        {
            int64_t tiempoActual =
                esp_timer_get_time();

            int64_t tiempoTranscurrido_ms =
                (tiempoActual - tiempoInicioLento) / 1000;

            int64_t tiempoRestante_ms =
                5000 - tiempoTranscurrido_ms;

            if (tiempoRestante_ms > 0)
            {
                printf(
                    "[TIME] Tiempo restante en modo lento: %lld ms\n",
                    tiempoRestante_ms
                );
            }

            if (tiempoTranscurrido_ms >= 5000)
            {
                modoRapido = true;
                sensorActivo = false;

                printf(
                    "[TIME] Timeout 5s -> regresando a modo RAPIDO\n"
                );
            }

            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        else
        {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void vTaskMonitor(void *pvParameters)
{
    while (1)
    {
        printf(
            "[MON] Heap libre: %lu bytes | "
            "Stack Blink: %u | "
            "Stack Button: %u | "
            "Stack Sensor: %u | "
            "Stack Timeout: %u\n",

            esp_get_free_heap_size(),

            uxTaskGetStackHighWaterMark(hBlink),
            uxTaskGetStackHighWaterMark(hButton),
            uxTaskGetStackHighWaterMark(hSensor),
            uxTaskGetStackHighWaterMark(hTimeout)
        );

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

bool idle_hook(void)
{
    static int64_t ultimoIdle = 0;

    int64_t ahora =
        esp_timer_get_time();

    if ((ahora - ultimoIdle) >= 2000000)
    {
        ultimoIdle = ahora;

        printf(
            "[IDLE] CPU libre - esperando evento de boton\n"
        );
    }

    return true;
}

void app_main(void)
{
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(
        LED_PIN,
        GPIO_MODE_OUTPUT
    );

    gpio_reset_pin(BTN_PIN);
    gpio_set_direction(
        BTN_PIN,
        GPIO_MODE_INPUT
    );

    gpio_pullup_en(BTN_PIN);

    adc_oneshot_unit_init_cfg_t init_config1 =
    {
        .unit_id = ADC_UNIT_1,
        .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
        .ulp_mode = ADC_ULP_MODE_DISABLE
    };

    adc_oneshot_new_unit(
        &init_config1,
        &adc1_handle
    );

    adc_oneshot_chan_cfg_t config =
    {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12
    };

    adc_oneshot_config_channel(
        adc1_handle,
        ADC_CHANNEL,
        &config
    );

    esp_register_freertos_idle_hook(
        idle_hook
    );

    printf(
        "=== Practica 1 FreeRTOS ESP32 - ESP-IDF ===\n"
    );

    printf(
        "Presiona BOOT/GPIO0 para activar modo lento\n"
    );

    xTaskCreate(
        vTaskBlink,
        "BlinkTask",
        2048,
        NULL,
        1,
        &hBlink
    );

    xTaskCreate(
        vTaskButton,
        "ButtonTask",
        2048,
        NULL,
        2,
        &hButton
    );

    xTaskCreate(
        vTaskSensor,
        "SensorTask",
        2048,
        NULL,
        3,
        &hSensor
    );

    xTaskCreate(
        vTaskTimeout,
        "TimeoutTask",
        2048,
        NULL,
        4,
        &hTimeout
    );

    xTaskCreate(
        vTaskMonitor,
        "MonitorTask",
        3072,
        NULL,
        5,
        &hMonitor
    );
}