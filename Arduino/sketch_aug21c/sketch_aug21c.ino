#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"

// =====================================================
// WIFI
// =====================================================

const char* ssid = "C++";
const char* password = "HAHAHAHA";

// =====================================================
// AI THINKER ESP32-CAM PIN CONFIG
// =====================================================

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

// =====================================================
// STREAM SETTINGS
// =====================================================

#define PART_BOUNDARY "123456789000000000000987654321"

static const char* STREAM_CONTENT_TYPE =
    "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;

static const char* STREAM_BOUNDARY =
    "\r\n--" PART_BOUNDARY "\r\n";

static const char* STREAM_PART =
    "Content-Type: image/jpeg\r\n"
    "Content-Length: %u\r\n\r\n";

httpd_handle_t camera_httpd = NULL;
httpd_handle_t stream_httpd = NULL;

// =====================================================
// CAMERA CAPTURE
// =====================================================

static esp_err_t capture_handler(httpd_req_t *req)
{
    camera_fb_t *fb = esp_camera_fb_get();

    if (!fb)
    {
        Serial.println("Camera capture failed");

        httpd_resp_send_500(req);

        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "image/jpeg");

    httpd_resp_set_hdr(
        req,
        "Access-Control-Allow-Origin",
        "*"
    );

    esp_err_t res = httpd_resp_send(
        req,
        (const char*)fb->buf,
        fb->len
    );

    esp_camera_fb_return(fb);

    return res;
}

// =====================================================
// CAMERA STREAM
// =====================================================

static esp_err_t stream_handler(httpd_req_t *req)
{
    camera_fb_t *fb = NULL;

    esp_err_t res = ESP_OK;

    uint8_t *jpg_buf = NULL;

    size_t jpg_buf_len = 0;

    char part_buf[64];

    res = httpd_resp_set_type(
        req,
        STREAM_CONTENT_TYPE
    );

    if (res != ESP_OK)
    {
        return res;
    }

    httpd_resp_set_hdr(
        req,
        "Access-Control-Allow-Origin",
        "*"
    );

    while (true)
    {
        fb = esp_camera_fb_get();

        if (!fb)
        {
            Serial.println("Camera capture failed");

            res = ESP_FAIL;

            break;
        }

        if (fb->format == PIXFORMAT_JPEG)
        {
            jpg_buf = fb->buf;

            jpg_buf_len = fb->len;
        }
        else
        {
            Serial.println("Frame is not JPEG");

            esp_camera_fb_return(fb);

            res = ESP_FAIL;

            break;
        }

        // Send boundary
        res = httpd_resp_send_chunk(
            req,
            STREAM_BOUNDARY,
            strlen(STREAM_BOUNDARY)
        );

        if (res != ESP_OK)
        {
            esp_camera_fb_return(fb);

            break;
        }

        // Send header
        int hlen = snprintf(
            part_buf,
            sizeof(part_buf),
            STREAM_PART,
            jpg_buf_len
        );

        res = httpd_resp_send_chunk(
            req,
            part_buf,
            hlen
        );

        if (res != ESP_OK)
        {
            esp_camera_fb_return(fb);

            break;
        }

        // Send JPEG
        res = httpd_resp_send_chunk(
            req,
            (const char*)jpg_buf,
            jpg_buf_len
        );

        esp_camera_fb_return(fb);

        fb = NULL;

        jpg_buf = NULL;

        if (res != ESP_OK)
        {
            break;
        }

        delay(30);
    }

    return res;
}

// =====================================================
// ROOT PAGE
// =====================================================

static esp_err_t index_handler(httpd_req_t *req)
{
    const char* html = R"rawliteral(

<!DOCTYPE html>

<html>

<head>

<meta name="viewport"
      content="width=device-width,initial-scale=1">

<title>ESP32-CAM</title>

<style>

body
{
    background:#111;
    color:white;
    text-align:center;
    font-family:Arial;
}

img
{
    width:95%;
    max-width:640px;
    border:3px solid white;
}

button
{
    padding:15px 25px;
    margin:10px;
    font-size:18px;
}

</style>

</head>

<body>

<h1>ESP32-CAM CAMERA SERVER</h1>

<p>Camera is working!</p>

<img id="camera">

<br>

<button onclick="startStream()">
Start Stream
</button>

<button onclick="capture()">
Capture
</button>

<script>

function startStream()
{
    document.getElementById("camera").src =
        "/stream";
}

function capture()
{
    window.open(
        "/capture",
        "_blank"
    );
}

startStream();

</script>

</body>

</html>

)rawliteral";

    httpd_resp_set_type(
        req,
        "text/html"
    );

    return httpd_resp_send(
        req,
        html,
        strlen(html)
    );
}

// =====================================================
// START CAMERA SERVER
// =====================================================

void startCameraServer()
{
    // -------------------------------
    // MAIN WEB SERVER
    // -------------------------------

    httpd_config_t config =
        HTTPD_DEFAULT_CONFIG();

    config.server_port = 80;

    httpd_uri_t index_uri;

    index_uri.uri = "/";

    index_uri.method = HTTP_GET;

    index_uri.handler = index_handler;

    index_uri.user_ctx = NULL;

    httpd_uri_t capture_uri;

    capture_uri.uri = "/capture";

    capture_uri.method = HTTP_GET;

    capture_uri.handler = capture_handler;

    capture_uri.user_ctx = NULL;

    if (httpd_start(
            &camera_httpd,
            &config
        ) == ESP_OK)
    {
        httpd_register_uri_handler(
            camera_httpd,
            &index_uri
        );

        httpd_register_uri_handler(
            camera_httpd,
            &capture_uri
        );

        Serial.println(
            "Camera web server started"
        );
    }

    // -------------------------------
    // STREAM SERVER
    // -------------------------------

    config.server_port = 81;

    httpd_uri_t stream_uri;

    stream_uri.uri = "/stream";

    stream_uri.method = HTTP_GET;

    stream_uri.handler = stream_handler;

    stream_uri.user_ctx = NULL;

    if (httpd_start(
            &stream_httpd,
            &config
        ) == ESP_OK)
    {
        httpd_register_uri_handler(
            stream_httpd,
            &stream_uri
        );

        Serial.println(
            "Stream server started"
        );
    }
}

// =====================================================
// SETUP
// =====================================================

void setup()
{
    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("==============================");
    Serial.println("ESP32-CAM CAMERA SERVER");
    Serial.println("==============================");

    // =================================================
    // CAMERA CONFIG
    // =================================================

    camera_config_t config;

    config.ledc_channel =
        LEDC_CHANNEL_0;

    config.ledc_timer =
        LEDC_TIMER_0;

    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;

    config.pin_xclk =
        XCLK_GPIO_NUM;

    config.pin_pclk =
        PCLK_GPIO_NUM;

    config.pin_vsync =
        VSYNC_GPIO_NUM;

    config.pin_href =
        HREF_GPIO_NUM;

    config.pin_sccb_sda =
        SIOD_GPIO_NUM;

    config.pin_sccb_scl =
        SIOC_GPIO_NUM;

    config.pin_pwdn =
        PWDN_GPIO_NUM;

    config.pin_reset =
        RESET_GPIO_NUM;

    config.xclk_freq_hz =
        20000000;

    // IMPORTANT
    // Start with QVGA
    config.frame_size =
        FRAMESIZE_QVGA;

    // IMPORTANT
    config.pixel_format =
        PIXFORMAT_JPEG;

    config.grab_mode =
        CAMERA_GRAB_LATEST;

    // PSRAM
    if (psramFound())
    {
        Serial.println("PSRAM FOUND");

        config.fb_location =
            CAMERA_FB_IN_PSRAM;

        config.jpeg_quality = 12;

        config.fb_count = 2;
    }
    else
    {
        Serial.println(
            "PSRAM NOT FOUND"
        );

        config.fb_location =
            CAMERA_FB_IN_DRAM;

        config.jpeg_quality = 15;

        config.fb_count = 1;
    }

    Serial.println(
        "Initializing camera..."
    );

    // =================================================
    // CAMERA INIT
    // =================================================

    esp_err_t err =
        esp_camera_init(&config);

    if (err != ESP_OK)
    {
        Serial.printf(
            "Camera init failed: 0x%x\n",
            err
        );

        Serial.println(
            "STOPPED"
        );

        return;
    }

    Serial.println();
    Serial.println(
        "********************************"
    );

    Serial.println(
        "CAMERA INITIALIZED SUCCESSFULLY"
    );

    Serial.println(
        "********************************"
    );

    // =================================================
    // SENSOR INFORMATION
    // =================================================

    sensor_t *s =
        esp_camera_sensor_get();

    if (s != NULL)
    {
        Serial.printf(
            "Sensor PID: 0x%x\n",
            s->id.PID
        );

        Serial.printf(
            "Sensor VER: 0x%x\n",
            s->id.VER
        );

        Serial.printf(
            "Sensor MIDH: 0x%x\n",
            s->id.MIDH
        );

        Serial.printf(
            "Sensor MIDL: 0x%x\n",
            s->id.MIDL
        );

        // Mirror / flip
        s->set_vflip(s, 1);

        s->set_brightness(s, 1);

        s->set_saturation(s, -1);
    }

    // =================================================
    // TEST CAPTURE
    // =================================================

    Serial.println();
    Serial.println(
        "Testing camera capture..."
    );

    camera_fb_t *fb =
        esp_camera_fb_get();

    if (!fb)
    {
        Serial.println(
            "IMAGE CAPTURE FAILED!"
        );

        return;
    }

    Serial.println(
        "IMAGE CAPTURE SUCCESS!"
    );

    Serial.printf(
        "Width: %d\n",
        fb->width
    );

    Serial.printf(
        "Height: %d\n",
        fb->height
    );

    Serial.printf(
        "Length: %d\n",
        fb->len
    );

    Serial.printf(
        "Format: %d\n",
        fb->format
    );

    esp_camera_fb_return(fb);

    // =================================================
    // WIFI
    // =================================================

    Serial.println();
    Serial.println(
        "Connecting WiFi..."
    );

    WiFi.begin(
        ssid,
        password
    );

    WiFi.setSleep(false);

    int count = 0;

    while (
        WiFi.status() != WL_CONNECTED
    )
    {
        delay(500);

        Serial.print(".");

        count++;

        if (count > 30)
        {
            Serial.println();

            Serial.println(
                "WiFi connection failed!"
            );

            return;
        }
    }

    Serial.println();

    Serial.println(
        "WiFi connected!"
    );

    Serial.print(
        "IP Address: "
    );

    Serial.println(
        WiFi.localIP()
    );

    // =================================================
    // START SERVER
    // =================================================

    startCameraServer();

    Serial.println();
    Serial.println(
        "=============================="
    );

    Serial.println(
        "CAMERA SERVER READY!"
    );

    Serial.print(
        "Open: http://"
    );

    Serial.println(
        WiFi.localIP()
    );

    Serial.print(
        "Stream: http://"
    );

    Serial.print(
        WiFi.localIP()
    );

    Serial.println(
        ":81/stream"
    );

    Serial.println(
        "=============================="
    );
}

// =====================================================
// LOOP
// =====================================================

void loop()
{
    delay(10000);
}