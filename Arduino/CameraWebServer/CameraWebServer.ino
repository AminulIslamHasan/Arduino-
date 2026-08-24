#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"

// =====================================================
// AI-THINKER ESP32-CAM PIN CONFIGURATION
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

// Built-in flash LED
#define LED_GPIO_NUM       4

// =====================================================
// WIFI
// =====================================================

const char *ssid = "C++";
const char *password = "HAHAHAHA";

// =====================================================
// CAMERA WEB SERVER
// =====================================================

httpd_handle_t camera_httpd = NULL;
httpd_handle_t stream_httpd = NULL;

static const char* STREAM_CONTENT_TYPE =
  "multipart/x-mixed-replace;boundary=frame";

static const char* STREAM_BOUNDARY = "\r\n--frame\r\n";

static const char* STREAM_PART =
  "Content-Type: image/jpeg\r\n"
  "Content-Length: %u\r\n\r\n";

// =====================================================
// CAPTURE IMAGE
// =====================================================

static esp_err_t capture_handler(httpd_req_t *req)
{
  camera_fb_t *fb = NULL;

  esp_err_t res = ESP_OK;

  fb = esp_camera_fb_get();

  if (!fb)
  {
    Serial.println("Camera capture failed");

    httpd_resp_send_500(req);

    return ESP_FAIL;
  }

  httpd_resp_set_type(req, "image/jpeg");

  httpd_resp_set_hdr(req, "Content-Disposition",
                    "inline; filename=capture.jpg");

  res = httpd_resp_send(req,
                        (const char *)fb->buf,
                        fb->len);

  esp_camera_fb_return(fb);

  return res;
}

// =====================================================
// STREAM CAMERA
// =====================================================

static esp_err_t stream_handler(httpd_req_t *req)
{
  camera_fb_t *fb = NULL;

  esp_err_t res = ESP_OK;

  char part_buf[64];

  res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);

  if (res != ESP_OK)
  {
    return res;
  }

  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  while (true)
  {
    fb = esp_camera_fb_get();

    if (!fb)
    {
      Serial.println("Camera capture failed");

      res = ESP_FAIL;

      break;
    }

    size_t hlen = snprintf(
      part_buf,
      sizeof(part_buf),
      STREAM_PART,
      fb->len
    );

    res = httpd_resp_send_chunk(
      req,
      part_buf,
      hlen
    );

    if (res == ESP_OK)
    {
      res = httpd_resp_send_chunk(
        req,
        (const char *)fb->buf,
        fb->len
      );
    }

    if (res == ESP_OK)
    {
      res = httpd_resp_send_chunk(
        req,
        STREAM_BOUNDARY,
        strlen(STREAM_BOUNDARY)
      );
    }

    esp_camera_fb_return(fb);

    if (res != ESP_OK)
    {
      break;
    }
  }

  return res;
}

// =====================================================
// INDEX PAGE
// =====================================================

static esp_err_t index_handler(httpd_req_t *req)
{
  const char *html =
    "<!DOCTYPE html>"
    "<html>"
    "<head>"
    "<title>ESP32-CAM</title>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "</head>"
    "<body>"
    "<h1>ESP32-CAM</h1>"
    "<img src='/stream' style='width:100%;max-width:800px;'>"
    "<br><br>"
    "<a href='/capture'>Capture Image</a>"
    "</body>"
    "</html>";

  httpd_resp_set_type(req, "text/html");

  return httpd_resp_send(
    req,
    html,
    strlen(html)
  );
}

// =====================================================
// START SERVER
// =====================================================

void startCameraServer()
{
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();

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

  httpd_uri_t stream_uri;

  stream_uri.uri = "/stream";
  stream_uri.method = HTTP_GET;
  stream_uri.handler = stream_handler;
  stream_uri.user_ctx = NULL;

  Serial.println("Starting Camera Web Server...");

  if (httpd_start(&camera_httpd, &config) == ESP_OK)
  {
    httpd_register_uri_handler(
      camera_httpd,
      &index_uri
    );

    httpd_register_uri_handler(
      camera_httpd,
      &capture_uri
    );
  }

  config.server_port += 1;
  config.ctrl_port += 1;

  if (httpd_start(&stream_httpd, &config) == ESP_OK)
  {
    httpd_register_uri_handler(
      stream_httpd,
      &stream_uri
    );
  }

  Serial.println("Camera Web Server Started");
}

// =====================================================
// SETUP
// =====================================================

void setup()
{
  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("================================");
  Serial.println("     ESP32-CAM CAMERA TEST");
  Serial.println("================================");

  // Flash LED
  pinMode(LED_GPIO_NUM, OUTPUT);

  digitalWrite(LED_GPIO_NUM, LOW);

  // ===================================================
  // CAMERA CONFIG
  // ===================================================

  camera_config_t config;

  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;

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

  config.pixel_format = PIXFORMAT_JPEG;

  // ===================================================
  // PSRAM
  // ===================================================

  if (psramFound())
  {
    Serial.println("PSRAM FOUND");

    config.frame_size = FRAMESIZE_VGA;

    config.jpeg_quality = 10;

    config.fb_count = 2;

    config.grab_mode = CAMERA_GRAB_LATEST;

    config.fb_location = CAMERA_FB_IN_PSRAM;
  }
  else
  {
    Serial.println("PSRAM NOT FOUND");

    config.frame_size = FRAMESIZE_QVGA;

    config.jpeg_quality = 12;

    config.fb_count = 1;

    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

    config.fb_location = CAMERA_FB_IN_DRAM;
  }

  // ===================================================
  // CAMERA INIT
  // ===================================================

  Serial.println("Initializing camera...");

  esp_err_t err = esp_camera_init(&config);

  if (err != ESP_OK)
  {
    Serial.printf(
      "Camera init failed with error 0x%x\n",
      err
    );

    Serial.println();
    Serial.println("CHECK:");
    Serial.println("1. Camera ribbon cable");
    Serial.println("2. Camera module");
    Serial.println("3. 5V power supply");
    Serial.println("4. AI-Thinker ESP32-CAM");

    while (true)
    {
      delay(1000);
    }
  }

  Serial.println("================================");
  Serial.println("CAMERA INITIALIZED SUCCESSFULLY");
  Serial.println("================================");

  // ===================================================
  // CAMERA SENSOR SETTINGS
  // ===================================================

  sensor_t *sensor = esp_camera_sensor_get();

  if (sensor)
  {
    sensor->set_framesize(
      sensor,
      FRAMESIZE_QVGA
    );

    sensor->set_brightness(
      sensor,
      1
    );

    sensor->set_saturation(
      sensor,
      -1
    );
  }

  // ===================================================
  // WIFI
  // ===================================================

  WiFi.begin(
    ssid,
    password
  );

  WiFi.setSleep(false);

  Serial.print("Connecting WiFi");

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);

    Serial.print(".");
  }

  Serial.println();

  Serial.println("WiFi Connected!");

  Serial.print("IP Address: ");

  Serial.println(
    WiFi.localIP()
  );

  // ===================================================
  // START SERVER
  // ===================================================

  startCameraServer();

  Serial.println();
  Serial.println("================================");
  Serial.println("CAMERA READY");
  Serial.print("Open: http://");
  Serial.print(WiFi.localIP());
  Serial.println("/");
  Serial.println("================================");
}

// =====================================================
// LOOP
// =====================================================

void loop()
{
  delay(10000);
}