#include <Arduino.h>
#include "esp_http_server.h"
#include "esp_camera.h"
#include "img_converters.h"

// =====================================
// HTTP SERVERS
// =====================================

httpd_handle_t camera_httpd = NULL;
httpd_handle_t stream_httpd = NULL;

// =====================================
// CAPTURE
// =====================================

static esp_err_t capture_handler(httpd_req_t *req)
{
    camera_fb_t *fb = esp_camera_fb_get();

    if (!fb)
    {
        Serial.println("Camera capture failed");

        httpd_resp_send_500(req);

        return ESP_FAIL;
    }

    uint8_t *jpg_buf = NULL;
    size_t jpg_len = 0;

    // =================================
    // RGB565 -> JPEG
    // =================================

    bool converted = frame2jpg(
        fb,
        80,
        &jpg_buf,
        &jpg_len
    );

    esp_camera_fb_return(fb);

    if (!converted)
    {
        Serial.println("JPEG conversion failed");

        httpd_resp_send_500(req);

        return ESP_FAIL;
    }

    httpd_resp_set_type(
        req,
        "image/jpeg"
    );

    httpd_resp_set_hdr(
        req,
        "Access-Control-Allow-Origin",
        "*"
    );

    esp_err_t res = httpd_resp_send(
        req,
        (const char *)jpg_buf,
        jpg_len
    );

    free(jpg_buf);

    return res;
}

// =====================================
// HOME PAGE
// =====================================

static esp_err_t index_handler(httpd_req_t *req)
{
    const char html[] = R"rawliteral(

<!DOCTYPE html>

<html>

<head>

<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>ESP32-CAM</title>

<style>

body
{
    background: #111;
    color: white;
    text-align: center;
    font-family: Arial;
}

h1
{
    margin-top: 20px;
}

img
{
    width: 320px;
    max-width: 95%;
    border: 3px solid white;
    border-radius: 10px;
}

button
{
    padding: 12px 20px;
    margin: 10px;
    font-size: 18px;
    border-radius: 8px;
}

</style>

</head>

<body>

<h1>ESP32-CAM</h1>

<img
id="camera"
src="/capture"
>

<br>

<button onclick="capture()">
Capture
</button>

<button onclick="stream()">
Live Stream
</button>

<script>

function capture()
{
    document.getElementById("camera").src =
        "/capture?t=" + Date.now();
}

function stream()
{
    document.getElementById("camera").src =
        "http://" +
        location.hostname +
        ":81/stream";
}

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

// =====================================
// STREAM
// =====================================

#define PART_BOUNDARY \
"123456789000000000000987654321"

static const char *_STREAM_CONTENT_TYPE =
"multipart/x-mixed-replace;boundary="
PART_BOUNDARY;

static const char *_STREAM_BOUNDARY =
"\r\n--"
PART_BOUNDARY
"\r\n";

static const char *_STREAM_PART =
"Content-Type: image/jpeg\r\n"
"Content-Length: %u\r\n\r\n";

// =====================================
// STREAM HANDLER
// =====================================

static esp_err_t stream_handler(httpd_req_t *req)
{
    esp_err_t res = ESP_OK;

    res = httpd_resp_set_type(
        req,
        _STREAM_CONTENT_TYPE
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
        camera_fb_t *fb =
            esp_camera_fb_get();

        if (!fb)
        {
            Serial.println(
                "Camera capture failed"
            );

            res = ESP_FAIL;

            break;
        }

        uint8_t *jpg_buf = NULL;
        size_t jpg_len = 0;

        // =================================
        // RGB565 -> JPEG
        // =================================

        bool converted = frame2jpg(
            fb,
            80,
            &jpg_buf,
            &jpg_len
        );

        esp_camera_fb_return(fb);

        if (!converted)
        {
            Serial.println(
                "JPEG conversion failed"
            );

            res = ESP_FAIL;

            break;
        }

        // =================================
        // Boundary
        // =================================

        res = httpd_resp_send_chunk(
            req,
            _STREAM_BOUNDARY,
            strlen(_STREAM_BOUNDARY)
        );

        if (res != ESP_OK)
        {
            free(jpg_buf);

            break;
        }

        // =================================
        // Header
        // =================================

        char part_buf[64];

        size_t hlen = snprintf(
            part_buf,
            sizeof(part_buf),
            _STREAM_PART,
            jpg_len
        );

        res = httpd_resp_send_chunk(
            req,
            part_buf,
            hlen
        );

        if (res != ESP_OK)
        {
            free(jpg_buf);

            break;
        }

        // =================================
        // Image
        // =================================

        res = httpd_resp_send_chunk(
            req,
            (const char *)jpg_buf,
            jpg_len
        );

        free(jpg_buf);

        if (res != ESP_OK)
        {
            break;
        }

        delay(30);
    }

    return res;
}

// =====================================
// START CAMERA SERVER
// =====================================

void startCameraServer()
{
    // =================================
    // SERVER PORT 80
    // =================================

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

    Serial.println(
        "Starting HTTP server..."
    );

    if (
        httpd_start(
            &camera_httpd,
            &config
        ) == ESP_OK
    )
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
            "HTTP server started!"
        );
    }

    // =================================
    // STREAM PORT 81
    // =================================

    config.server_port = 81;

    config.ctrl_port = 32769;

    httpd_uri_t stream_uri;

    stream_uri.uri = "/stream";
    stream_uri.method = HTTP_GET;
    stream_uri.handler = stream_handler;
    stream_uri.user_ctx = NULL;

    Serial.println(
        "Starting stream server..."
    );

    if (
        httpd_start(
            &stream_httpd,
            &config
        ) == ESP_OK
    )
    {
        httpd_register_uri_handler(
            stream_httpd,
            &stream_uri
        );

        Serial.println(
            "Stream server started!"
        );
    }
}