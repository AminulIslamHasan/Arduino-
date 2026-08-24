#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>

// ======================================================
// CONFIGURATION - CHANGE THESE TO MATCH YOUR NETWORK
// ======================================================
const char* WIFI_SSID = "C++";
const char* WIFI_PASS = "HAHAHAHA";

#define SERVER_HOST "helmet-beta.vercel.app"  // Vercel deployed backend
#define SERVER_PORT 443                          // HTTPS port
#define DEVICE_ID   "gate-camera-01"            // Unique Camera Identifier

const char* serverPath = "/api/detect";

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

// ── Status WebServer (port 80) + Raw MJPEG Server (port 81) ──
WebServer statusServer(80);
WiFiServer mjpegServer(81);
WiFiClient mjpegClient;

WiFiClientSecure client;  // HTTPS client for Vercel
unsigned long lastTrigger = 0;
// Auto-capture disabled: stream server needs full loop() attention.
// AI detection is triggered by button press (Pin 13) or browser Auto Scan.
const unsigned long CAPTURE_INTERVAL = 30000; // every 30s (effectively disabled when streaming)

void initCamera() {

  camera_config_t cfg = {};

  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer = LEDC_TIMER_0;

  cfg.pin_d0 = Y2_GPIO_NUM;
  cfg.pin_d1 = Y3_GPIO_NUM;
  cfg.pin_d2 = Y4_GPIO_NUM;
  cfg.pin_d3 = Y5_GPIO_NUM;
  cfg.pin_d4 = Y6_GPIO_NUM;
  cfg.pin_d5 = Y7_GPIO_NUM;
  cfg.pin_d6 = Y8_GPIO_NUM;
  cfg.pin_d7 = Y9_GPIO_NUM;

  cfg.pin_xclk = XCLK_GPIO_NUM;
  cfg.pin_pclk = PCLK_GPIO_NUM;
  cfg.pin_vsync = VSYNC_GPIO_NUM;
  cfg.pin_href = HREF_GPIO_NUM;

  cfg.pin_sscb_sda = SIOD_GPIO_NUM;
  cfg.pin_sscb_scl = SIOC_GPIO_NUM;

  cfg.pin_pwdn = PWDN_GPIO_NUM;
  cfg.pin_reset = RESET_GPIO_NUM;

  cfg.xclk_freq_hz = 20000000;

  // IMPORTANT FOR GC2145
  cfg.pixel_format = PIXFORMAT_RGB565;

  // Keep resolution low for faster processing
  cfg.frame_size = FRAMESIZE_QVGA;

  cfg.jpeg_quality = 12;

  cfg.fb_count = 2;

  if (psramFound()) {
    cfg.fb_count = 2;
    cfg.grab_mode = CAMERA_GRAB_LATEST;
  } else {
    cfg.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&cfg);

  if (err != ESP_OK) {
    Serial.printf("[ERROR] Camera init failed: 0x%x\n", err);
    while (true) {
      delay(1000);
    }
  }

  sensor_t *s = esp_camera_sensor_get();

  if (s) {
    s->set_brightness(s, 1);
    s->set_contrast(s, 1);
    s->set_saturation(s, 0);
    s->set_whitebal(s, 1);
    s->set_exposure_ctrl(s, 1);
    s->set_gain_ctrl(s, 1);
    s->set_aec2(s, 1);
    s->set_ae_level(s, 1);
  }

  Serial.println("[INFO] GC2145 camera initialized.");
}

// ======================================================
// MJPEG STREAM HANDLER (port 81)  -  non-blocking
// Called every loop() iteration to push one frame
// ======================================================
void handleStreamClients() {
  // Accept new client if none connected
  if (!mjpegClient || !mjpegClient.connected()) {
    WiFiClient newClient = mjpegServer.available();
    if (newClient) {
      mjpegClient = newClient;
      Serial.println("[STREAM] Browser connected on port 81!");

      // Read and discard the browser's HTTP GET request
      unsigned long reqTimeout = millis();
      while (mjpegClient.connected()) {
        if (mjpegClient.available()) {
          String line = mjpegClient.readStringUntil('\n');
          if (line == "\r") break; // blank line = end of HTTP headers
        }
        if (millis() - reqTimeout > 2000) break;
      }

      // Send MJPEG multipart headers
      mjpegClient.println("HTTP/1.1 200 OK");
      mjpegClient.println("Access-Control-Allow-Origin: *");
      mjpegClient.println("Content-Type: multipart/x-mixed-replace; boundary=--mjpegboundary");
      mjpegClient.println("Cache-Control: no-cache");
      mjpegClient.println("Connection: keep-alive");
      mjpegClient.println();
    }
    return; // wait for next loop to push frame
  }

  // Push one JPEG frame to connected client
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return;

  mjpegClient.println("--mjpegboundary");
  mjpegClient.println("Content-Type: image/jpeg");
  mjpegClient.print("Content-Length: ");
  mjpegClient.println(fb->len);
  mjpegClient.println();
  mjpegClient.write(fb->buf, fb->len);
  mjpegClient.println();

  esp_camera_fb_return(fb);
}

// ======================================================
// STATUS PAGE HANDLER  ->  GET /
// ======================================================
void handleRoot() {
  String html = "<html><body style='font-family:sans-serif;padding:20px'>";
  html += "<h2>ESP32-CAM Helmet Detection</h2>";
  html += "<p>Device ID: <b>" + String(DEVICE_ID) + "</b></p>";
  html += "<p>IP: <b>" + WiFi.localIP().toString() + "</b></p>";
  html += "<hr><h3>Stream endpoints:</h3><ul>";
  html += "<li>MJPEG stream: <b>http://" + WiFi.localIP().toString() + ":81/stream</b></li>";
  html += "<li>Snapshot: <a href='/capture'>/capture</a></li>";
  html += "</ul>";
  html += "<img src='http://" + WiFi.localIP().toString() + ":81/stream' style='width:640px;border:2px solid #333;border-radius:8px'>";
  html += "</body></html>";
  statusServer.send(200, "text/html", html);
}

// ======================================================
// SINGLE CAPTURE HANDLER  ->  GET /capture
// ======================================================
void handleCapture() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    statusServer.send(500, "text/plain", "Camera capture failed");
    return;
  }
  statusServer.sendHeader("Access-Control-Allow-Origin", "*");
  statusServer.sendHeader("Content-Disposition", "inline; filename=capture.jpg");
  statusServer.send_P(200, "image/jpeg", (const char*)fb->buf, fb->len);
  esp_camera_fb_return(fb);
}

// Low-level helper to transmit HTTP request over TCP socket
bool postMultipartData(camera_fb_t* fb, String& responseStr) {
  client.setInsecure(); // Skip SSL certificate verification
  if (!client.connect(SERVER_HOST, SERVER_PORT)) {
    return false;
  }

  String boundary = "----ESP32Boundary";
  
  // Part 1: deviceId field
  String deviceIdPart = "--" + boundary + "\r\n";
  deviceIdPart += "Content-Disposition: form-data; name=\"deviceId\"\r\n\r\n";
  deviceIdPart += String(DEVICE_ID) + "\r\n";

  // Part 2: imageFile header
  String imageHeaderPart = "--" + boundary + "\r\n";
  imageHeaderPart += "Content-Disposition: form-data; name=\"imageFile\"; filename=\"snap.jpg\"\r\n";
  imageHeaderPart += "Content-Type: image/jpeg\r\n\r\n";

  // Part 3: multipart tail
  String tailPart = "\r\n--" + boundary + "--\r\n";

  int contentLength = deviceIdPart.length() + imageHeaderPart.length() + fb->len + tailPart.length();

  // Send HTTP Header
  client.println("POST " + String(serverPath) + " HTTP/1.1");
  client.println("Host: " + String(SERVER_HOST));
  client.println("Content-Type: multipart/form-data; boundary=" + boundary);
  client.println("Content-Length: " + String(contentLength));
  client.println("Connection: close");
  client.println();

  // Send HTTP Body Parts
  client.print(deviceIdPart);
  client.print(imageHeaderPart);
  client.write(fb->buf, fb->len);
  client.print(tailPart);

  Serial.println("[INFO] Image payload transmitted! Awaiting backend response...");

  long timeout = millis();
  while (!client.available()) {
    if (millis() - timeout > 15000) {
      client.stop();
      responseStr = "Timeout";
      return false;
    }
  }

  String rawResponse = "";
  while (client.available()) {
    rawResponse += (char)client.read();
  }
  client.stop();

  int jsonIndex = rawResponse.indexOf("\r\n\r\n");
  responseStr = (jsonIndex != -1) ? rawResponse.substring(jsonIndex + 4) : rawResponse;
  return true;
}

String sendImageToAPI(camera_fb_t* fb) {
  Serial.print("[INFO] Connecting to Express Backend server: ");
  Serial.print(SERVER_HOST);
  Serial.print(":");
  Serial.println(SERVER_PORT);

  String response = "";
  
  // Attempt 1
  bool success = postMultipartData(fb, response);
  
  // Retry Logic: Retry once after 2 seconds if attempt 1 fails
  if (!success) {
    Serial.println("[WARNING] Initial connection failed! Retrying in 2 seconds...");
    delay(2000);
    success = postMultipartData(fb, response);
  }

  if (success) {
    Serial.println("[SUCCESS] Backend response received successfully.");
  } else {
    Serial.println("[ERROR] Failed to send image to Express Backend after retry.");
  }

  return response;
}

void checkHelmets() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[INFO] WiFi disconnected! Reconnecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 20) {
      delay(500); Serial.print("."); tries++;
    }
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("\n[ERROR] WiFi reconnect failed!");
      return;
    }
    Serial.println("\n[INFO] WiFi reconnected!");
  }

  // Warm-up frame
  camera_fb_t* fb = esp_camera_fb_get();
  esp_camera_fb_return(fb);
  delay(200);

  // Real frame capture
  fb = esp_camera_fb_get();
  if (!fb) { Serial.println("[ERROR] Camera capture failed"); return; }
  
  Serial.println("[INFO] Photo captured! Transmitting to Node.js backend...");
  String result = sendImageToAPI(fb);
  esp_camera_fb_return(fb);

  Serial.println("==================================================");
  Serial.println("Backend Response Payload: " + result);
  Serial.println("==================================================");
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIGGER_BTN, INPUT_PULLUP);
  initCamera();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("[INFO] Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\n[INFO] Connected! IP Address: " + WiFi.localIP().toString());

  // ── Register status server routes ──
  statusServer.on("/", handleRoot);
  statusServer.on("/capture", handleCapture);
  statusServer.begin();

  // ── Start raw MJPEG server on port 81 ──
  mjpegServer.begin();

  Serial.println("[INFO] Servers started!");
  Serial.println("[INFO] Stream URL  ->  http://" + WiFi.localIP().toString() + ":81/stream");
  Serial.println("[INFO] Status URL  ->  http://" + WiFi.localIP().toString() + "/");
}

void loop() {
  // Handle MJPEG stream clients (non-blocking, one frame per loop)
  handleStreamClients();

  // Handle status server requests
  statusServer.handleClient();

  // Option A: Physical Button Trigger (Pin 13)
  if (digitalRead(TRIGGER_BTN) == LOW && millis() - lastTrigger > 500) {
    lastTrigger = millis();
    Serial.println("[TRIGGER] Button pressed! Capturing image...");
    checkHelmets();
  }

  // Option B: Automatic Interval Capture (Every 2 seconds)
  if (millis() - lastTrigger >= CAPTURE_INTERVAL) {
    lastTrigger = millis();
    Serial.println("[AUTO] 2-second timer triggered! Capturing frame...");
    checkHelmets();
  }
}