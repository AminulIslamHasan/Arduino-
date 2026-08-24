#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>

const char* WIFI_SSID = "C++";
const char* WIFI_PASS = "HAHAHAHA";
const char* API_KEY = "YOUR_API_KEY";
const char* serverName = "www.circuitdigest.cloud";
const char* serverPath = "/api/v1/helmet-detection/detect";
const int serverPort = 443;

#define TRIGGER_BTN 13
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

WiFiClientSecure client;
unsigned long lastTrigger = 0;

void initCamera() {
  camera_config_t cfg = {};
  cfg.ledc_channel = LEDC_CHANNEL_0; cfg.ledc_timer = LEDC_TIMER_0;
  cfg.pin_d0 = Y2_GPIO_NUM; cfg.pin_d1 = Y3_GPIO_NUM;
  cfg.pin_d2 = Y4_GPIO_NUM; cfg.pin_d3 = Y5_GPIO_NUM;
  cfg.pin_d4 = Y6_GPIO_NUM; cfg.pin_d5 = Y7_GPIO_NUM;
  cfg.pin_d6 = Y8_GPIO_NUM; cfg.pin_d7 = Y9_GPIO_NUM;
  cfg.pin_xclk = XCLK_GPIO_NUM; cfg.pin_pclk = PCLK_GPIO_NUM;
  cfg.pin_vsync = VSYNC_GPIO_NUM; cfg.pin_href = HREF_GPIO_NUM;
  cfg.pin_sscb_sda = SIOD_GPIO_NUM; cfg.pin_sscb_scl = SIOC_GPIO_NUM;
  cfg.pin_pwdn = PWDN_GPIO_NUM; cfg.pin_reset = RESET_GPIO_NUM;
  cfg.xclk_freq_hz = 20000000;
  cfg.pixel_format = PIXFORMAT_JPEG;
  cfg.frame_size = FRAMESIZE_VGA; 
  cfg.jpeg_quality = 10;
  cfg.fb_count = 1;

  if (esp_camera_init(&cfg) != ESP_OK) {
    Serial.println("Camera init failed!"); while (1) delay(1000);
  }

  sensor_t* s = esp_camera_sensor_get();
  s->set_brightness(s, 1);
  s->set_contrast(s, 2);
  s->set_saturation(s, 0);
  s->set_whitebal(s, 1);
  s->set_exposure_ctrl(s, 1);
  s->set_gain_ctrl(s, 1);
  s->set_aec2(s, 1);
  s->set_ae_level(s, 1);
  Serial.println("Camera initialized.");
}

String sendImageToAPI(camera_fb_t* fb) {
  Serial.println("Connecting to server...");
  if (!client.connect(serverName, serverPort)) {
    Serial.println("Connection failed to: " + String(serverName));
    return "Connection failed";
  }
  Serial.println("Connected to server!");

  String boundary = "----ESP32Boundary";
  String head = "--" + boundary + "
Content-Disposition: form-data; name="imageFile"; filename="snap.jpg"
Content-Type: image/jpeg

";
  String tail = "
--" + boundary + "--
";
  int contentLen = head.length() + fb->len + tail.length();

  client.println("POST " + String(serverPath) + " HTTP/1.1");
  client.println("Host: " + String(serverName));
  client.println("X-API-Key: " + String(API_KEY));
  client.println("Content-Type: multipart/form-data; boundary=" + boundary);
  client.println("Content-Length: " + String(contentLen));
  client.println("Connection: close");
  client.println();
  client.print(head);
  client.write(fb->buf, fb->len);
  client.print(tail);
  
  Serial.println("Image sent! Waiting for response...");
  long t = millis();
  while (!client.available()) {
    if (millis() - t > 15000) {
      client.stop();
      return "Timeout";
    }
  }

  String response = "";
  while (client.available()) response += (char)client.read();
  client.stop();
  int j = response.indexOf("

");
  return (j != -1) ? response.substring(j + 4) : response;
}

void checkHelmets() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected! Reconnecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 20) {
      delay(500); Serial.print("."); tries++;
    }
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi reconnect failed!");
      return;
    }
    Serial.println("WiFi reconnected!");
  }

  // Warm-up frame
  camera_fb_t* fb = esp_camera_fb_get();
  esp_camera_fb_return(fb);
  delay(200);

  // Real frame
  fb = esp_camera_fb_get();
  if (!fb) { Serial.println("Capture failed"); return; }
  Serial.println("Photo captured! Sending to API...");
  String result = sendImageToAPI(fb);
  esp_camera_fb_return(fb);
  Serial.println("Response: " + result);
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIGGER_BTN, INPUT_PULLUP);
  initCamera();
  client.setInsecure();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to WiFi");
  while (!WiFi.isConnected()) { delay(500); Serial.print("."); }
  Serial.println("
Connected: " + WiFi.localIP().toString());
}

void loop() {
  if (digitalRead(TRIGGER_BTN) == LOW && millis() - lastTrigger > 500) {
    lastTrigger = millis();
    Serial.println("Button pressed! Capturing image...");
    checkHelmets();
  }
}