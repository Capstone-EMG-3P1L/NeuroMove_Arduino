// ============================================================
// EMG Data Collector for AI Training
// Labels: 1=left / 2=right / 3=neutral / 4=clench(stop)
//
// Serial 명령어:
//   1  → 레이블: LEFT  (왼쪽 볼)
//   2  → 레이블: RIGHT (오른쪽 볼)
//   3  → 레이블: NEUTRAL (가만히)
//   4  → 레이블: CLENCH (교근 힘줌)
//   s  → 수집 시작
//   p  → 수집 일시정지
// ============================================================

// =======================
// 센서 핀
// =======================
const int CH0 = 34;
const int CH1 = 35;
const int CH2 = 32;

// =======================
// 샘플링 설정
// =======================
const int WINDOW_SIZE   = 32;
const int SAMPLING_RATE = 200;                          // Hz
const int SAMPLE_DELAY_US = 1000000 / SAMPLING_RATE;   // 5000 us

// =======================
// 레이블 정의
// =======================
#define LABEL_NONE    0
#define LABEL_LEFT    1
#define LABEL_RIGHT   2
#define LABEL_NEUTRAL 3
#define LABEL_CLENCH  4

const char* LABEL_NAMES[] = {"none", "left", "right", "neutral", "clench"};

// =======================
// 상태
// =======================
int     currentLabel   = LABEL_NONE;
bool    collecting     = false;
unsigned long seqNum   = 0;

// =======================
// 버퍼
// =======================
int ch0Buf[WINDOW_SIZE];
int ch1Buf[WINDOW_SIZE];
int ch2Buf[WINDOW_SIZE];

// =======================
// setup
// =======================
void setup() {
  Serial.begin(115200);
  delay(500);

  analogReadResolution(12);   // 0~4095

  pinMode(CH0, INPUT);
  pinMode(CH1, INPUT);
  pinMode(CH2, INPUT);

  // CSV 헤더 출력
  printHeader();

  printHelp();
}

// =======================
// loop
// =======================
void loop() {
  // Serial 명령 처리
  handleSerial();

  // 수집 중이고 레이블이 지정된 경우에만 window 전송
  if (collecting && currentLabel != LABEL_NONE) {
    collectAndPrint();
  } else {
    delay(10);
  }
}

// =======================
// Serial 명령 처리
// =======================
void handleSerial() {
  if (!Serial.available()) return;

  char cmd = Serial.read();

  switch (cmd) {
    case '1':
      currentLabel = LABEL_LEFT;
      Serial.print("# LABEL -> ");
      Serial.println(LABEL_NAMES[currentLabel]);
      break;

    case '2':
      currentLabel = LABEL_RIGHT;
      Serial.print("# LABEL -> ");
      Serial.println(LABEL_NAMES[currentLabel]);
      break;

    case '3':
      currentLabel = LABEL_NEUTRAL;
      Serial.print("# LABEL -> ");
      Serial.println(LABEL_NAMES[currentLabel]);
      break;

    case '4':
      currentLabel = LABEL_CLENCH;
      Serial.print("# LABEL -> ");
      Serial.println(LABEL_NAMES[currentLabel]);
      break;

    case 's':
    case 'S':
      collecting = true;
      Serial.println("# COLLECTING START");
      break;

    case 'p':
    case 'P':
      collecting = false;
      Serial.println("# COLLECTING PAUSED");
      break;

    default:
      break;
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
// CSV 한 줄 출력
// 형식: seq,timestamp_ms,label,ch0_0,ch0_1,...,ch1_0,...,ch2_0,...
// =======================
void collectAndPrint() {
  collectSamples();

  // '#' 으로 시작하는 줄은 Python 쪽에서 주석으로 무시
  Serial.print(seqNum);
  Serial.print(",");
  Serial.print(millis());
  Serial.print(",");
  Serial.print(LABEL_NAMES[currentLabel]);

  for (int i = 0; i < WINDOW_SIZE; i++) {
    Serial.print(",");
    Serial.print(ch0Buf[i]);
  }
  for (int i = 0; i < WINDOW_SIZE; i++) {
    Serial.print(",");
    Serial.print(ch1Buf[i]);
  }
  for (int i = 0; i < WINDOW_SIZE; i++) {
    Serial.print(",");
    Serial.print(ch2Buf[i]);
  }

  Serial.println();

  seqNum++;
}

// =======================
// CSV 헤더
// =======================
void printHeader() {
  Serial.print("seq,timestamp_ms,label");
  for (int i = 0; i < WINDOW_SIZE; i++) {
    Serial.print(",ch0_"); Serial.print(i);
  }
  for (int i = 0; i < WINDOW_SIZE; i++) {
    Serial.print(",ch1_"); Serial.print(i);
  }
  for (int i = 0; i < WINDOW_SIZE; i++) {
    Serial.print(",ch2_"); Serial.print(i);
  }
  Serial.println();
}

// =======================
// 도움말
// =======================
void printHelp() {
  Serial.println("# ============================================");
  Serial.println("# EMG Collector Ready");
  Serial.println("# Commands:");
  Serial.println("#   1 = label: LEFT");
  Serial.println("#   2 = label: RIGHT");
  Serial.println("#   3 = label: NEUTRAL");
  Serial.println("#   4 = label: CLENCH");
  Serial.println("#   s = start collecting");
  Serial.println("#   p = pause collecting");
  Serial.println("# ============================================");
}
