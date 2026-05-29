#include <WiFi.h>
#include <ArduinoWebsockets.h>
#include <ArduinoJson.h>

using namespace websockets;

// =======================
// WiFi 정보
// =======================
const char* WIFI_SSID = "";
const char* WIFI_PASS = "";

// =======================
// WebSocket 서버 주소
// =======================
const char* WS_URL = "";

// =======================
// Let's Encrypt ISRG Root X1
// =======================
const char* ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQvr3N0v5Y9e4HlnlMA0GCSqGSIb3DQEBCwUA
MEoxCzAJBgNVBAYTAlVTMRYwFAYDVQQKEw1JbnRlcm5ldCBTZWN1cml0eSBS
ZXNlYXJjaCBHcm91cDEjMCEGA1UEAxMaSVNSRyBSb290IFgxMB4XDTIwMDkw
NDEwMDAwMFoXDTI1MDkxNTE2MDAwMFowTzELMAkGA1UEBhMCVVMxKDAmBgNV
BAoTH0ludGVybmV0IFNlY3VyaXR5IFJlc2VhcmNoIEdyb3VwMRYwFAYDVQQD
Ew1JU1JHIFJvb3QgWDEwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIKAoIC
AQDFHdcY6EH9yHlSxK9K0N9xD3aS2i6a3Vw4f1E5l9qLG2n9wIu4b0+vQx
QjKx2Xw2S8F3YfP7O4n7JXv4nq4H1ZgFj3sC1Yc0z6CkQWDbxRIXqZQJv
cYqZlM9zYyxuDg7gDpXb3WxQJw5R3xVb2k7Wm8F0XU4cX1k2lP9qjxQq
-----END CERTIFICATE-----
)EOF";

// =======================
// 장치 정보
// =======================
String deviceId = "emg-esp32-A12F";

// =======================
// 센서 핀
// =======================
const int CH0 = 34;
const int CH1 = 35;
const int CH2 = 32;

// =======================
// 샘플링 설정
// =======================
const int WINDOW_SIZE = 32;
const int SAMPLING_RATE = 200;
const int SAMPLE_DELAY_US = 1000000 / SAMPLING_RATE;

// =======================
// WebSocket
// =======================
WebsocketsClient client;
bool wsConnected = false;
unsigned long seq = 0;

// =======================
// 버퍼
// =======================
int ch0Buf[WINDOW_SIZE];
int ch1Buf[WINDOW_SIZE];
int ch2Buf[WINDOW_SIZE];

// =======================
// WiFi 연결
// =======================
void connectWiFi() {
  Serial.print("Connecting WiFi");

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

// =======================
// WebSocket 이벤트 설정
// =======================
void setupSocket() {
  client.setCACert(ROOT_CA);

  client.onMessage([](WebsocketsMessage msg) {
    Serial.println("=== SERVER RESPONSE ===");
    Serial.println(msg.data());
  });

  client.onEvent([](WebsocketsEvent event, String data) {
    if (event == WebsocketsEvent::ConnectionOpened) {
      Serial.println("WebSocket Connected");
      wsConnected = true;
    }

    if (event == WebsocketsEvent::ConnectionClosed) {
      Serial.println("WebSocket Closed");
      wsConnected = false;
    }

    if (event == WebsocketsEvent::GotPing) {
      Serial.println("Got Ping");
    }

    if (event == WebsocketsEvent::GotPong) {
      Serial.println("Got Pong");
    }
  });
}

// =======================
// WebSocket 연결
// =======================
void connectWS() {
  Serial.println("Connecting WebSocket...");

  bool ok = client.connect(WS_URL);

  if (!ok) {
    Serial.println("WebSocket Connect Fail");
    wsConnected = false;
  }
}

// =======================
// 샘플 수집
// =======================
void collectSamples() {
  for (int i = 0; i < WINDOW_SIZE; i++) {
    ch0Buf[i] = analogRead(CH0);
    ch1Buf[i] = analogRead(CH1);
    ch2Buf[i] = analogRead(CH2);

    delayMicroseconds(SAMPLE_DELAY_US);
  }
}

// =======================
// JSON 생성
// =======================
String makeJson() {
  DynamicJsonDocument doc(8192);

  doc["deviceId"] = deviceId;
  doc["sequenceNumber"] = seq;
  doc["timestamp"] = millis();
  doc["samplingRate"] = SAMPLING_RATE;
  doc["windowSize"] = WINDOW_SIZE;

  JsonArray channels = doc.createNestedArray("channels");

  JsonObject c0 = channels.createNestedObject();
  c0["channelIndex"] = 0;
  JsonArray s0 = c0.createNestedArray("samples");
  for (int i = 0; i < WINDOW_SIZE; i++) {
    s0.add(ch0Buf[i]);
  }

  JsonObject c1 = channels.createNestedObject();
  c1["channelIndex"] = 1;
  JsonArray s1 = c1.createNestedArray("samples");
  for (int i = 0; i < WINDOW_SIZE; i++) {
    s1.add(ch1Buf[i]);
  }

  JsonObject c2 = channels.createNestedObject();
  c2["channelIndex"] = 2;
  JsonArray s2 = c2.createNestedArray("samples");
  for (int i = 0; i < WINDOW_SIZE; i++) {
    s2.add(ch2Buf[i]);
  }

  String json;
  serializeJson(doc, json);

  return json;
}

// =======================
// window 전송
// =======================
void sendWindow() {
  collectSamples();

  String payload = makeJson();

  bool ok = client.send(payload);

  Serial.print("Send seq=");
  Serial.print(seq);
  Serial.print(" result=");
  Serial.println(ok ? "OK" : "FAIL");

  if (ok) {
    seq++;
  }
}

// =======================
// setup
// =======================
void setup() {
  Serial.begin(115200);
  delay(1000);

  analogReadResolution(12);

  pinMode(CH0, INPUT);
  pinMode(CH1, INPUT);
  pinMode(CH2, INPUT);

  connectWiFi();
  setupSocket();
  connectWS();
}

// =======================
// loop
// =======================
void loop() {
  client.poll();

  if (WiFi.status() != WL_CONNECTED) {
    wsConnected = false;
    connectWiFi();
  }

  if (!wsConnected) {
    delay(1000);
    connectWS();
    return;
  }

  sendWindow();

  delay(100);
}