#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WebSocketsClient.h>

// =========================
// WiFi / Backend 설정
// =========================
const char* WIFI_SSID = "";
const char* WIFI_PASS = "";

const char* DEVICE_INFO_API_URL = "http://SERVER_IP/api/motor-devices-info";
const char* API_KEY             = "";

const char* WS_HOST = "";
const int   WS_PORT = ;
const char* WS_PATH = "/ws/motor";

// =========================
// 모터 핀 설정
// ESP32 GPIO26 → L298N IN1
// ESP32 GPIO27 → L298N IN2
// ESP32 GPIO14 → L298N IN3
// ESP32 GPIO12 → L298N IN4
// =========================
const int IN1 = 26;
const int IN2 = 27;
const int IN3 = 14;
const int IN4 = 12;

// =========================
// 전역 상태
// =========================
bool deviceInfoSent = false;
unsigned long lastRetryTime = 0;
const unsigned long RETRY_INTERVAL = 5000;

String deviceId;
WebSocketsClient webSocket;
bool wsConnected   = false;
bool needsRegister = false;

// =========================
// 모터 제어 함수
// =========================
void stopLeftMotor() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
}

void stopRightMotor() {
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

void stopMotor() {
  stopLeftMotor();
  stopRightMotor();
  Serial.println("[MOTOR] STOP");
}

void forwardMotor() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  Serial.println("[MOTOR] FORWARD");
}

// 좌회전: 오른쪽 바퀴만 전진
void leftMotor() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  Serial.println("[MOTOR] LEFT");
}

// 우회전: 왼쪽 바퀴만 전진
void rightMotor() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  Serial.println("[MOTOR] RIGHT");
}

// =========================
// 디바이스 ID 생성
// =========================
String generateDeviceId() {
  uint64_t chipId = ESP.getEfuseMac();
  uint32_t high = (uint32_t)(chipId >> 24);
  uint32_t low  = (uint32_t)(chipId & 0xFFFFFF);
  char idBuffer[40];
  snprintf(idBuffer, sizeof(idBuffer), "motor-esp32-%06X%06X", high & 0xFFFFFF, low);
  return String(idBuffer);
}

// =========================
// WiFi 연결
// =========================
void connectWiFi() {
  WiFi.disconnect(true);
  delay(1000);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("[WiFi] connecting");
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    retry++;
    if (retry > 40) {
      Serial.println("\n[WiFi] Failed to connect");
      return;
    }
  }
  Serial.println();
  Serial.println("[WiFi] connected");
  Serial.print("[WiFi] IP: ");
  Serial.println(WiFi.localIP());
}

// =========================
// REST API 송신
// =========================
bool sendMotorDeviceInfoToBackend() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[HTTP] WiFi not connected");
    return false;
  }

  HTTPClient http;
  http.begin(DEVICE_INFO_API_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-API-KEY", API_KEY);
  http.setTimeout(5000);

  StaticJsonDocument<256> reqDoc;
  reqDoc["motorDeviceId"]    = deviceId;
  reqDoc["connectionStatus"] = "CONNECTED";

  String requestBody;
  serializeJson(reqDoc, requestBody);

  Serial.println("[HTTP] Sending motor device info...");
  Serial.print("[HTTP] URL: ");  Serial.println(DEVICE_INFO_API_URL);
  Serial.print("[HTTP] BODY: "); Serial.println(requestBody);

  int httpResponseCode = http.POST(requestBody);
  String responseBody  = http.getString();

  Serial.print("[HTTP] Response code: "); Serial.println(httpResponseCode);
  Serial.print("[HTTP] Response body: "); Serial.println(responseBody);

  if (httpResponseCode >= 200 && httpResponseCode < 300) {
    DynamicJsonDocument resDoc(512);
    DeserializationError error = deserializeJson(resDoc, responseBody);
    if (error) {
      Serial.print("[HTTP] JSON parse failed: ");
      Serial.println(error.c_str());
      http.end();
      return false;
    }
    bool success = resDoc["success"] | false;
    if (success) {
      Serial.println("[HTTP] Device info registered successfully");
      http.end();
      return true;
    } else {
      Serial.println("[HTTP] success=false in response");
    }
  } else {
    Serial.println("[HTTP] Request failed");
  }

  http.end();
  return false;
}

// =========================
// WebSocket: drive_result 전송
// =========================
void sendDriveResult(const String& command, const String& status, const String& reason) {
  if (!wsConnected) return;

  StaticJsonDocument<256> doc;
  doc["type"]    = "drive_result";
  doc["command"] = command;
  doc["status"]  = status;
  if (reason.length() > 0) doc["reason"] = reason;

  String msg;
  serializeJson(doc, msg);
  webSocket.sendTXT(msg);
  Serial.print("[WS] drive_result 전송: ");
  Serial.println(msg);
}

// =========================
// WebSocket: 드라이브 명령 처리
//
// AI → 백엔드 → 모터:
//   REST           → 이전 상태 유지 (아무것도 안 함)
//   LEFT           → 좌회전 (연속 2회 확정 후 전송)
//   RIGHT          → 우회전 (연속 2회 확정 후 전송)
//   STOP           → 정지
//   EMERGENCY_STOP → 비상 정지
//
// 백엔드 자체 생성 명령:
//   FORWARD        → LEFT/RIGHT 확정 후 500ms 뒤 직진 복귀
//   FINISH         → 세션 종료 시 즉시 정지
// =========================
void handleDriveCommand(const String& command) {

  if (command == "REST") {
    // 이전 상태 유지 — 모터 상태 변경 없음
    Serial.println("[MOTOR] REST - 상태 유지");
    sendDriveResult(command, "ok", "");
  }

  else if (command == "FORWARD") {
    forwardMotor();
    sendDriveResult(command, "ok", "");
  }

  else if (command == "LEFT") {
    leftMotor();
    sendDriveResult(command, "ok", "");
  }

  else if (command == "RIGHT") {
    rightMotor();
    sendDriveResult(command, "ok", "");
  }

  else if (command == "STOP") {
    stopMotor();
    sendDriveResult(command, "ok", "");
  }

  else if (command == "EMERGENCY_STOP") {
    stopMotor();
    Serial.println("[MOTOR] EMERGENCY_STOP");
    sendDriveResult(command, "ok", "emergency stop executed");
  }

  else if (command == "FINISH") {
    stopMotor();
    Serial.println("[MOTOR] FINISH - 세션 종료");
    sendDriveResult(command, "ok", "session finished");
  }

  else {
    Serial.print("[WS] 알 수 없는 명령: ");
    Serial.println(command);
    sendDriveResult(command, "error", "unknown command");
  }
}

// =========================
// WebSocket 이벤트 핸들러
// =========================
void webSocketEvent(WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {

    case WStype_CONNECTED: {
      wsConnected   = true;
      needsRegister = true;
      Serial.printf("[WS] 연결됨: ws://%s:%d%s\n", WS_HOST, WS_PORT, WS_PATH);
      break;
    }

    case WStype_DISCONNECTED: {
      wsConnected   = false;
      needsRegister = false;
      stopMotor();
      Serial.println("[WS] 연결 끊김 → STOP → 재연결 대기 중...");
      break;
    }

    case WStype_TEXT: {
      String msg = String((char*)payload);
      Serial.print("[WS] 수신: ");
      Serial.println(msg);

      StaticJsonDocument<256> doc;
      DeserializationError err = deserializeJson(doc, msg);
      if (err) {
        Serial.print("[WS] JSON 파싱 오류: ");
        Serial.println(err.c_str());
        break;
      }

      String msgType = doc["type"] | "";
      String command = doc["command"] | "";

      if (msgType == "drive_command") {
        Serial.print("[WS] drive_command 수신: ");
        Serial.println(command);
        handleDriveCommand(command);
      } else {
        Serial.print("[WS] 알 수 없는 type: ");
        Serial.println(msgType);
      }
      break;
    }

    case WStype_PING:
      Serial.println("[WS] PING");
      break;

    case WStype_PONG:
      Serial.println("[WS] PONG");
      break;

    default:
      break;
  }
}

// =========================
// WebSocket 연결
// =========================
void connectWebSocket() {
  Serial.printf("[WS] 연결 시도: ws://%s:%d%s\n", WS_HOST, WS_PORT, WS_PATH);
  webSocket.setExtraHeaders("X-API-KEY: ");
  webSocket.begin(WS_HOST, WS_PORT, WS_PATH);
  webSocket.onEvent(webSocketEvent);
  webSocket.setReconnectInterval(5000);
}

// =========================
// Arduino 기본 함수
// =========================
void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  stopMotor();

  deviceId = generateDeviceId();
  Serial.print("[DEVICE] deviceId: ");
  Serial.println(deviceId);

  connectWiFi();

  deviceInfoSent = sendMotorDeviceInfoToBackend();
  lastRetryTime  = millis();

  if (deviceInfoSent) {
    Serial.println("[SETUP] Redis 등록 성공 → WebSocket 연결 시작");
    connectWebSocket();
  } else {
    Serial.println("[SETUP] Redis 등록 실패 → 재시도 대기");
  }
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] 연결 끊김 → 재연결 중...");
    stopMotor();
    wsConnected    = false;
    deviceInfoSent = false;
    connectWiFi();
  }

  if (!deviceInfoSent && millis() - lastRetryTime >= RETRY_INTERVAL) {
    deviceInfoSent = sendMotorDeviceInfoToBackend();
    lastRetryTime  = millis();
    if (deviceInfoSent) {
      Serial.println("[LOOP] Redis 재등록 성공 → WebSocket 연결 시작");
      connectWebSocket();
    }
  }

  if (deviceInfoSent) {
    webSocket.loop();

    if (wsConnected && needsRegister) {
      needsRegister = false;
      StaticJsonDocument<128> doc;
      doc["type"]     = "register";
      doc["deviceId"] = deviceId;
      String msg;
      serializeJson(doc, msg);
      webSocket.sendTXT(msg);
      Serial.print("[WS] register 전송: ");
      Serial.println(msg);
    }
  }
}
