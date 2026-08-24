#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>

// =====================================
// AI THINKER ESP32-CAM PINS
// =====================================

#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0

#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

#define LED_GPIO_NUM       4

// =====================================
// WIFI
// =====================================

const char* ssid = "C++";
const char* password = "HAHAHAHA";

// =====================================
// CAMERA SERVER FUNCTION
// =====================================

void startCameraServer();

void setup()
{
    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("==============================");
    Serial.println("ESP32-CAM CAMERA SERVER");
    Serial.println("==============================");

    // =================================
    // Check PSRAM
    // =================================

    if (psramFound())
    {
        Serial.println("PSRAM FOUND");
    }
    else
    {
        Serial.println("PSRAM NOT FOUND");
    }

    // =================================
    // CAMERA CONFIGURATION
    // =================================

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

    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;

    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;

    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    config.xclk_freq_hz = 20000000;

    // =================================
    // IMPORTANT CHANGE
    // =================================

    // JPEG বাদ
    config.pixel_format = PIXFORMAT_RGB565;

    // তোমার successful test-এর resolution
    config.frame_size = FRAMESIZE_QVGA;

    config.jpeg_quality = 12;

    // RGB565-এর জন্য 1 buffer
    config.fb_count = 1;

    if (psramFound())
    {
        config.fb_location = CAMERA_FB_IN_PSRAM;
    }
    else
    {
        config.fb_location = CAMERA_FB_IN_DRAM;
    }

    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

    // =================================
    // INITIALIZE CAMERA
    // =================================

    Serial.println("Initializing camera...");

    esp_err_t err = esp_camera_init(&config);

    if (err != ESP_OK)
    {
        Serial.print("Camera init failed: 0x");
        Serial.println(err, HEX);

        Serial.println("Camera initialization FAILED");

        while (true)
        {
            delay(1000);
        }
    }

    Serial.println();
    Serial.println("******************************");
    Serial.println("CAMERA INITIALIZED SUCCESSFULLY");
    Serial.println("******************************");

    // =================================
    // SENSOR INFORMATION
    // =================================

    sensor_t* sensor = esp_camera_sensor_get();

    if (sensor == NULL)
    {
        Serial.println("Sensor not found!");

        while (true)
        {
            delay(1000);
        }
    }

    Serial.print("Sensor PID: 0x");
    Serial.println(sensor->id.PID, HEX);

    Serial.print("Sensor VER: 0x");
    Serial.println(sensor->id.VER, HEX);

    Serial.print("Sensor MIDH: 0x");
    Serial.println(sensor->id.MIDH, HEX);

    Serial.print("Sensor MIDL: 0x");
    Serial.println(sensor->id.MIDL, HEX);

    // =================================
    // SENSOR SETTINGS
    // =================================

    sensor->set_framesize(sensor, FRAMESIZE_QVGA);
    sensor->set_brightness(sensor, 0);
    sensor->set_contrast(sensor, 0);
    sensor->set_saturation(sensor, 0);

    // =================================
    // TEST CAPTURE
    // =================================

    Serial.println();
    Serial.println("Testing camera capture...");

    camera_fb_t* fb = esp_camera_fb_get();

    if (fb == NULL)
    {
        Serial.println("IMAGE CAPTURE FAILED!");
    }
    else
    {
        Serial.println("IMAGE CAPTURE SUCCESS!");

        Serial.print("Width: ");
        Serial.println(fb->width);

        Serial.print("Height: ");
        Serial.println(fb->height);

        Serial.print("Length: ");
        Serial.println(fb->len);

        Serial.print("Format: ");
        Serial.println(fb->format);

        esp_camera_fb_return(fb);
    }

    // =================================
    // FLASH LED
    // =================================

    pinMode(LED_GPIO_NUM, OUTPUT);
    digitalWrite(LED_GPIO_NUM, LOW);

    // =================================
    // WIFI
    // =================================

    Serial.println();
    Serial.println("Connecting to WiFi...");

    WiFi.begin(ssid, password);
    WiFi.setSleep(false);

    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("WiFi connected!");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    // =================================
    // START SERVER
    // =================================

    Serial.println();
    Serial.println("Starting Camera Server...");

    startCameraServer();

    Serial.println();
    Serial.println("==============================");
    Serial.println("CAMERA SERVER STARTED");
    Serial.println("==============================");

    Serial.print("Open: http://");
    Serial.println(WiFi.localIP());

    Serial.print("Capture: http://");
    Serial.print(WiFi.localIP());
    Serial.println("/capture");

    Serial.print("Stream: http://");
    Serial.print(WiFi.localIP());
    Serial.println(":81/stream");

    Serial.println("==============================");
}

void loop()
{
    delay(10000);
}