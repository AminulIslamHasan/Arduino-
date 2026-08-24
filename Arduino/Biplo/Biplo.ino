#include <Arduino.h>
#include <WiFi.h>
#include "esp_camera.h"
#include "board_config.h"

// =====================================================
// WIFI
// =====================================================

const char* WIFI_SSID = "C++";
const char* WIFI_PASSWORD = "HAHAHAHA";

// =====================================================
// CAMERA SERVER
// =====================================================

void startCameraServer();

// =====================================================
// SETUP
// =====================================================

void setup()
{
    Serial.begin(115200);
    Serial.setDebugOutput(true);

    delay(1000);

    Serial.println();
    Serial.println("==============================");
    Serial.println("ESP32-CAM GC2145 SERVER");
    Serial.println("==============================");

    // -------------------------------------------------
    // PSRAM
    // -------------------------------------------------

    if (psramFound())
    {
        Serial.println("PSRAM FOUND");
    }
    else
    {
        Serial.println("WARNING: PSRAM NOT FOUND");
    }

    // -------------------------------------------------
    // CAMERA CONFIG
    // -------------------------------------------------

    camera_config_t config;

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;

    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;

    config.pin_xclk  = XCLK_GPIO_NUM;
    config.pin_pclk  = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href  = HREF_GPIO_NUM;

    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;

    config.pin_pwdn  = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    // -------------------------------------------------
    // IMPORTANT FOR GC2145
    // -------------------------------------------------

    // DO NOT use PIXFORMAT_JPEG here.
    // GC2145 does not provide JPEG directly.

    config.pixel_format = PIXFORMAT_RGB565;

    // QVGA = 320x240
    // Good balance between speed and image quality.
    config.frame_size = FRAMESIZE_QVGA;

    config.xclk_freq_hz = 20000000;

    // PSRAM
    if (psramFound())
    {
        config.fb_location = CAMERA_FB_IN_PSRAM;
        config.fb_count = 2;
    }
    else
    {
        config.fb_location = CAMERA_FB_IN_DRAM;
        config.fb_count = 1;
    }

    // Latest frame is better for live streaming
    config.grab_mode = CAMERA_GRAB_LATEST;

    Serial.println("Initializing camera...");

    // -------------------------------------------------
    // CAMERA INIT
    // -------------------------------------------------

    esp_err_t err = esp_camera_init(&config);

    if (err != ESP_OK)
    {
        Serial.printf(
            "Camera init failed: 0x%x\n",
            err
        );

        Serial.println("Camera initialization FAILED");

        while (true)
        {
            delay(1000);
        }
    }

    Serial.println();
    Serial.println("********************************");
    Serial.println("CAMERA INITIALIZED SUCCESSFULLY");
    Serial.println("********************************");

    // -------------------------------------------------
    // SENSOR INFORMATION
    // -------------------------------------------------

    sensor_t* sensor = esp_camera_sensor_get();

    if (sensor != NULL)
    {
        Serial.printf(
            "Sensor PID: 0x%04X\n",
            sensor->id.PID
        );

        Serial.printf(
            "Sensor VER: 0x%02X\n",
            sensor->id.VER
        );

        Serial.printf(
            "Sensor MIDH: 0x%02X\n",
            sensor->id.MIDH
        );

        Serial.printf(
            "Sensor MIDL: 0x%02X\n",
            sensor->id.MIDL
        );

        // -------------------------------------------------
        // IMAGE SETTINGS
        // -------------------------------------------------

        sensor->set_framesize(
            sensor,
            FRAMESIZE_QVGA
        );

        // Brightness
        sensor->set_brightness(sensor, 0);

        // Contrast
        sensor->set_contrast(sensor, 0);

        // Saturation
        sensor->set_saturation(sensor, 0);
    }

    // -------------------------------------------------
    // WIFI
    // -------------------------------------------------

    Serial.println();
    Serial.println("Connecting to WiFi...");

    WiFi.mode(WIFI_STA);

    WiFi.begin(
        WIFI_SSID,
        WIFI_PASSWORD
    );

    // Disable WiFi power saving.
    // This helps live streaming latency.
    WiFi.setSleep(false);

    int retry = 0;

    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);

        Serial.print(".");

        retry++;

        if (retry > 40)
        {
            Serial.println();
            Serial.println("WiFi connection FAILED");
            ESP.restart();
        }
    }

    Serial.println();
    Serial.println("WiFi connected!");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    // -------------------------------------------------
    // START CAMERA SERVER
    // -------------------------------------------------

    startCameraServer();

    Serial.println();
    Serial.println("==============================");
    Serial.println("CAMERA SERVER STARTED");
    Serial.println("==============================");

    Serial.print("Open: http://");
    Serial.println(WiFi.localIP());

    Serial.print("Stream: http://");
    Serial.print(WiFi.localIP());
    Serial.println("/stream");

    Serial.print("Capture: http://");
    Serial.print(WiFi.localIP());
    Serial.println("/capture");
}

// =====================================================
// LOOP
// =====================================================

void loop()
{
    delay(1000);
}