#include "esp_camera.h"
#include "img_converters.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>

// ======================================================
// WIFI + API
// ======================================================

const char* WIFI_SSID = "C++";
const char* WIFI_PASS = "HAHAHAHA";

// নতুন API key এখানে বসাও
const char* API_KEY = "cd_ami_200826";

const char* serverName = "helmet-beta.vercel.app";
const char* serverPath = "/?fbclid=IwY2xjawT07LhwZG9mBGV4dG4DYWVtAjExAGJyaWQRMVh3UGFpYTNmcWVnQVloTDRzcnRjBmFwcF9pZAEwAAEeqaF47r2CjYoRhI7xzjIYZP1K_sxxL0NV4TV0knK5LjwCTyf-77iTcSChOaU_aem_MVwYHjHAKVT7Y6eDA4B3OQ";
const int serverPort = 443;


// ======================================================
// BUTTON
// ======================================================

#define TRIGGER_BTN 13


// ======================================================
// AI THINKER ESP32-CAM / GC2145 PIN
// ======================================================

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
#define Y2_GPIO_NUM       5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22


// ======================================================
// VARIABLES
// ======================================================

WiFiClientSecure client;

unsigned long lastTrigger = 0;

const unsigned long buttonDelay = 1500;


// ======================================================
// WIFI CONNECT
// ======================================================

bool connectWiFi() {

  Serial.println();
  Serial.println("================================");
  Serial.println("Connecting to WiFi...");
  Serial.println("================================");

  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);

  WiFi.begin(
    WIFI_SSID,
    WIFI_PASS
  );

  int tries = 0;

  while (
    WiFi.status() != WL_CONNECTED &&
    tries < 30
  ) {

    delay(500);

    Serial.print(".");

    tries++;
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("================================");
    Serial.println("WiFi CONNECTED!");
    Serial.println("================================");

    Serial.print("SSID: ");
    Serial.println(WiFi.SSID());

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    Serial.print("RSSI: ");
    Serial.println(WiFi.RSSI());

    return true;
  }

  Serial.println();
  Serial.println("================================");
  Serial.println("WiFi CONNECTION FAILED!");
  Serial.println("================================");

  Serial.print("WiFi status: ");
  Serial.println(WiFi.status());

  Serial.println("Check:");
  Serial.println("1. WiFi name");
  Serial.println("2. WiFi password");
  Serial.println("3. Use 2.4GHz WiFi");
  Serial.println("4. Check ESP32-CAM power");

  return false;
}


// ======================================================
// CAMERA INITIALIZATION
// ======================================================

bool initCamera() {

  Serial.println();
  Serial.println("================================");
  Serial.println("Initializing Camera...");
  Serial.println("================================");


  camera_config_t cfg = {};

  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer   = LEDC_TIMER_0;


  // Data pins

  cfg.pin_d0 = Y2_GPIO_NUM;
  cfg.pin_d1 = Y3_GPIO_NUM;
  cfg.pin_d2 = Y4_GPIO_NUM;
  cfg.pin_d3 = Y5_GPIO_NUM;
  cfg.pin_d4 = Y6_GPIO_NUM;
  cfg.pin_d5 = Y7_GPIO_NUM;
  cfg.pin_d6 = Y8_GPIO_NUM;
  cfg.pin_d7 = Y9_GPIO_NUM;


  // Clock

  cfg.pin_xclk = XCLK_GPIO_NUM;
  cfg.pin_pclk = PCLK_GPIO_NUM;

  cfg.pin_vsync = VSYNC_GPIO_NUM;
  cfg.pin_href  = HREF_GPIO_NUM;


  // SCCB

  cfg.pin_sccb_sda = SIOD_GPIO_NUM;
  cfg.pin_sccb_scl = SIOC_GPIO_NUM;


  // Power

  cfg.pin_pwdn  = PWDN_GPIO_NUM;
  cfg.pin_reset = RESET_GPIO_NUM;


  cfg.xclk_freq_hz = 20000000;


  // ==================================================
  // IMPORTANT FOR GC2145
  // ==================================================

  cfg.pixel_format = PIXFORMAT_RGB565;


  // QVGA = 320 x 240
  // Lower memory usage

  cfg.frame_size = FRAMESIZE_QVGA;


  // Used later during RGB565 -> JPEG

  cfg.jpeg_quality = 12;


  // Only one frame buffer

  cfg.fb_count = 1;


  // Use PSRAM if available

  cfg.fb_location = CAMERA_FB_IN_PSRAM;


  cfg.grab_mode = CAMERA_GRAB_WHEN_EMPTY;


  // ==================================================
  // CAMERA INIT
  // ==================================================

  esp_err_t err = esp_camera_init(&cfg);


  if (err != ESP_OK) {

    Serial.print("Camera init failed! Error: 0x");

    Serial.println(
      err,
      HEX
    );

    return false;
  }


  // ==================================================
  // SENSOR
  // ==================================================

  sensor_t* s =
    esp_camera_sensor_get();


  Serial.print("Camera Sensor PID: 0x");

  Serial.println(
    s->id.PID,
    HEX
  );


  // ==================================================
  // CAMERA SETTINGS
  // ==================================================

  s->set_brightness(
    s,
    1
  );

  s->set_contrast(
    s,
    1
  );

  s->set_saturation(
    s,
    0
  );

  s->set_whitebal(
    s,
    1
  );

  s->set_exposure_ctrl(
    s,
    1
  );

  s->set_gain_ctrl(
    s,
    1
  );


  Serial.println(
    "Camera initialized successfully."
  );


  return true;
}


// ======================================================
// SEND JPEG TO CIRCUITDIGEST API
// ======================================================

String sendJPEGToAPI(
  uint8_t* jpgBuffer,
  size_t jpgLength
) {

  Serial.println();
  Serial.println("================================");
  Serial.println("Connecting to Helmet API...");
  Serial.println("================================");


  // Fresh HTTPS client

  WiFiClientSecure apiClient;

  // Testing mode
  apiClient.setInsecure();


  // ==================================================
  // CONNECT SERVER
  // ==================================================

  if (
    !apiClient.connect(
      serverName,
      serverPort
    )
  ) {

    Serial.println(
      "API connection failed!"
    );

    return "API connection failed";
  }


  Serial.println(
    "API connected!"
  );


  // ==================================================
  // MULTIPART
  // ==================================================

  String boundary =
    "----ESP32HelmetBoundary";


  String head =
    "--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"imageFile\"; filename=\"snap.jpg\"\r\n"
    "Content-Type: image/jpeg\r\n"
    "\r\n";


  String tail =
    "\r\n--" + boundary + "--\r\n";


  size_t contentLength =
    head.length() +
    jpgLength +
    tail.length();


  Serial.print(
    "JPEG size: "
  );

  Serial.print(
    jpgLength
  );

  Serial.println(
    " bytes"
  );


  // ==================================================
  // HTTP REQUEST
  // ==================================================

  apiClient.print(
    "POST "
  );

  apiClient.print(
    serverPath
  );

  apiClient.println(
    " HTTP/1.1"
  );


  apiClient.print(
    "Host: "
  );

  apiClient.println(
    serverName
  );


  apiClient.print(
    "X-API-Key: "
  );

  apiClient.println(
    API_KEY
  );


  apiClient.print(
    "Content-Type: multipart/form-data; boundary="
  );

  apiClient.println(
    boundary
  );


  apiClient.print(
    "Content-Length: "
  );

  apiClient.println(
    contentLength
  );


  apiClient.println(
    "Connection: close"
  );


  // End headers

  apiClient.println();


  // ==================================================
  // SEND MULTIPART HEADER
  // ==================================================

  apiClient.print(
    head
  );


  // ==================================================
  // SEND JPEG
  // ==================================================

  size_t written =
    apiClient.write(
      jpgBuffer,
      jpgLength
    );


  Serial.print(
    "JPEG uploaded: "
  );

  Serial.print(
    written
  );

  Serial.println(
    " bytes"
  );


  // ==================================================
  // END MULTIPART
  // ==================================================

  apiClient.print(
    tail
  );


  Serial.println(
    "Waiting for API response..."
  );


  // ==================================================
  // WAIT RESPONSE
  // ==================================================

  unsigned long start =
    millis();


  while (
    !apiClient.available()
  ) {

    if (
      millis() - start > 30000
    ) {

      Serial.println(
        "API timeout!"
      );

      apiClient.stop();

      return "API timeout";
    }

    delay(20);
  }


  // ==================================================
  // READ RESPONSE
  // ==================================================

  String response = "";


  unsigned long lastData =
    millis();


  while (
    apiClient.connected() ||
    apiClient.available()
  ) {

    while (
      apiClient.available()
    ) {

      char c =
        apiClient.read();

      response += c;

      lastData =
        millis();
    }


    if (
      millis() - lastData > 3000
    ) {

      break;
    }

    delay(1);
  }


  apiClient.stop();


  // ==================================================
  // PRINT RAW RESPONSE
  // ==================================================

  Serial.println();
  Serial.println(
    "========== RAW API RESPONSE =========="
  );

  Serial.println(
    response
  );

  Serial.println(
    "======================================"
  );


  // ==================================================
  // HTTP STATUS
  // ==================================================

  int statusPosition =
    response.indexOf(
      "HTTP/1.1 "
    );


  if (
    statusPosition >= 0
  ) {

    String statusCode =
      response.substring(
        statusPosition + 9,
        statusPosition + 12
      );


    Serial.print(
      "HTTP Status: "
    );

    Serial.println(
      statusCode
    );
  }


  // ==================================================
  // EXTRACT JSON BODY
  // ==================================================

  int bodyPosition =
    response.indexOf(
      "\r\n\r\n"
    );


  if (
    bodyPosition >= 0
  ) {

    String body =
      response.substring(
        bodyPosition + 4
      );


    return body;
  }


  return response;
}


// ======================================================
// CAPTURE + RGB565 TO JPEG + API
// ======================================================

void checkHelmets() {

  // ==================================================
  // WIFI CHECK
  // ==================================================

  if (
    WiFi.status() != WL_CONNECTED
  ) {

    Serial.println(
      "WiFi disconnected!"
    );


    if (
      !connectWiFi()
    ) {

      return;
    }
  }


  // ==================================================
  // CAMERA CAPTURE
  // ==================================================

  Serial.println();
  Serial.println(
    "Capturing image..."
  );


  camera_fb_t* fb =
    esp_camera_fb_get();


  if (
    fb == NULL
  ) {

    Serial.println(
      "Camera capture failed!"
    );

    return;
  }


  Serial.print(
    "Image: "
  );

  Serial.print(
    fb->width
  );

  Serial.print(
    " x "
  );

  Serial.println(
    fb->height
  );


  Serial.print(
    "RGB565 size: "
  );

  Serial.print(
    fb->len
  );

  Serial.println(
    " bytes"
  );


  // ==================================================
  // RGB565 -> JPEG
  // ==================================================

  uint8_t* jpgBuffer =
    NULL;

  size_t jpgLength =
    0;


  Serial.println(
    "Converting RGB565 to JPEG..."
  );


  bool converted =
    fmt2jpg(

      fb->buf,

      fb->len,

      fb->width,

      fb->height,

      PIXFORMAT_RGB565,

      70,

      &jpgBuffer,

      &jpgLength
    );


  // Return camera memory

  esp_camera_fb_return(
    fb
  );


  // ==================================================
  // CONVERSION CHECK
  // ==================================================

  if (
    !converted ||
    jpgBuffer == NULL
  ) {

    Serial.println(
      "JPEG conversion failed!"
    );

    return;
  }


  Serial.println(
    "JPEG conversion successful!"
  );


  Serial.print(
    "JPEG size: "
  );

  Serial.print(
    jpgLength
  );

  Serial.println(
    " bytes"
  );


  // ==================================================
  // SEND API
  // ==================================================

  String result =
    sendJPEGToAPI(
      jpgBuffer,
      jpgLength
    );


  // ==================================================
  // FREE JPEG MEMORY
  // ==================================================

  free(
    jpgBuffer
  );


  // ==================================================
  // RESULT
  // ==================================================

  Serial.println();
  Serial.println(
    "========== HELMET API RESULT =========="
  );

  Serial.println(
    result
  );

  Serial.println(
    "========================================"
  );
}


// ======================================================
// SETUP
// ======================================================

void setup() {

  Serial.begin(
    115200
  );


  delay(
    1000
  );


  Serial.println();
  Serial.println(
    "===================================="
  );

  Serial.println(
    "ESP32-CAM HELMET DETECTION"
  );

  Serial.println(
    "GC2145 RGB565 -> JPEG -> API"
  );

  Serial.println(
    "===================================="
  );


  // ==================================================
  // BUTTON
  // ==================================================

  pinMode(
    TRIGGER_BTN,
    INPUT_PULLUP
  );


  // ==================================================
  // WIFI FIRST
  // ==================================================

  // Camera-এর আগে WiFi connect করানো হচ্ছে

  if (
    !connectWiFi()
  ) {

    Serial.println();
    Serial.println(
      "WiFi failed."
    );

    Serial.println(
      "Restarting in 5 seconds..."
    );

    delay(
      5000
    );

    ESP.restart();
  }


  // ==================================================
  // CAMERA
  // ==================================================

  if (
    !initCamera()
  ) {

    Serial.println(
      "Camera initialization failed!"
    );

    while (true) {

      delay(
        1000
      );
    }
  }


  // ==================================================
  // HTTPS
  // ==================================================

  client.setInsecure();


  Serial.println();
  Serial.println(
    "===================================="
  );

  Serial.println(
    "SYSTEM READY!"
  );

  Serial.println(
    "Press GPIO13 button."
  );

  Serial.println(
    "===================================="
  );
}


// ======================================================
// LOOP
// ======================================================

void loop() {

  if (
    digitalRead(TRIGGER_BTN) == LOW
  ) {

    if (
      millis() - lastTrigger >
      buttonDelay
    ) {

      lastTrigger =
        millis();


      Serial.println();
      Serial.println(
        "BUTTON PRESSED!"
      );


      checkHelmets();


      Serial.println();
      Serial.println(
        "Ready for next capture."
      );
    }
  }


  delay(
    20
  );
}