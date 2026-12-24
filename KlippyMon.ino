/* ESP32 Dev Module 
   NO OTA 2MB APP/2MB SPIFFS
*/

#include "Settings.h"     // some basic settings (language, TimeZone)
#include "Translation.h"  // language translations
#include "Ntfy.h"         // for push nofitications if you want them
#include "NTP_Time.h"     // time server change
#include <XPT2046_Touchscreen.h>  // tap for stats

//#define FORMAT_LittleFS  // Wipe LittleFS and all files! Disable after use.

#define VERSION "v5.3"
#define hostNameCYD "KlippyMon"
#define CONFIG "/config.txt"  // pre-4.2 settings, read once then moved to NVS

// ---------------- GAUGE IDs ----------------
#define nozzleGauge 1
#define progressGauge 2
#define bedGauge 3

// ---------------- LAYOUT Y POSITIONS ----------------

#define clockBottomY 44  // tighten clock up
#define printerNameY 60  // tighter below clock
#define headingY 77      // gauge headings
#define gaugeY 112       // arc centres (moved up 16px)
#define dataY 110        // gauge values
#define statusZoneY 146  // status zone starts earlier
#define graphicX 65      // re-centre: (240-110)/2
#define graphicY 147     // graphic starts here, ends at 257
#define endTimeY 284     // ETA/End line (257 + 4 + ~11px font)
#define filenameY 300    // filename
#define versionY 308     // version string
#define statusZoneH (versionY - 16 - statusZoneY)
#define belowClockY 44  // start of area below clock, used for fillRect clears
#define chamberX 32     // for display a chamber temp if you have one
#define chamberY 195    // ditto
#define fanX 208        // U1 top cover fans, right of the picture
#define exhaustY 171
#define recircY 219
#define toolLabelY 138  // active tool, in the nozzle gauge's bottom gap
// ---------------- RGB LED ----------------
#define RED_PIN 22
#define GREEN_PIN 16
#define BLUE_PIN 17

// ---------------- DISPLAY ----------------
#define SCREEN_W 240
#define SCREEN_H 320

TFT_eSPI tft = TFT_eSPI();

// ---------------- TOUCH (own SPI bus, TFT is on HSPI) ----------------
#define XPT2046_IRQ 36   // T_IRQ
#define XPT2046_MOSI 32  // T_DIN
#define XPT2046_MISO 39  // T_OUT
#define XPT2046_CLK 25   // T_CLK
#define XPT2046_CS 33    // T_CS
SPIClass touchscreenSPI = SPIClass(VSPI);
XPT2046_Touchscreen touchscreen(XPT2046_CS, XPT2046_IRQ);

// ---------------- STATS SCREEN ----------------
#define STATS_MS 20000    // back to the printer screen after this
#define statsNameY 76
#define statsIpY 98
#define statsHeadY 128
#define statsRowY 154     // first stat line
#define statsRowH 22
#define statsLeftX 12
#define STATS_ROWS 6
#define statsBarX 20      // counting progress bar
#define statsBarY 284
#define statsBarW 200
#define statsBarH 10

struct PrintStats {
  bool ok;
  bool countsOk;
  uint32_t jobs, done, cancelled;
  float printTime, filament, longest;  // seconds, mm, seconds
};
PrintStats stats;  // last saved, shown at once on a tap
volatile bool statsDone = false;  // netTask has fetched them
uint32_t statsDueAt = 0;  // print ended: fetch and save, 0 = none
#define STATS_AFTER_MS 15000  // gives Moonraker time to file the job
bool statsOn = false;
bool statsShown = false;  // values drawn, 20 s timer running
volatile uint8_t statsPct = 255;  // job count progress from netTask, 255 = no bar
uint8_t statsBarPct = 255;  // what the bar shows
uint32_t statsAt = 0;
int16_t statsValueX = 0;
bool redrawETA = false;
String finishedFile = "";  // for redrawing the finished screen
bool finishedOK = true;
bool finishedCancelled = false;  // stopped by the user, not an error

// ---------------- MAINTENANCE ----------------
uint16_t maintHours = 0;  // print hours between services, 0 = off
uint8_t maintMonths = 0;  // months between services, 0 = off
uint32_t maintDate = 0;   // UTC of the last service, 0 = not started
float maintBase = -1;     // printer's total print time then, -1 = take from next stats
bool maintSent = false;   // ntfy sent for this service
bool maintDue = false;

// ---------------- PRINTER STATE ----------------
bool foundPrinter = false;
String printerName = "";
char netName[33] = hostNameCYD;  // CYD's network name: Fluidd name, else KlippyMon

String printState;
float progress, nozzleTemp, nozzleTarget, bedTemp, bedTarget, printDuration, totalDuration;
uint16_t progressPercent;
uint16_t lastNozzleTemp = 9999, lastBedTemp = 9999, lastProgress = 9999;
int8_t activeTool = -1;  // T0-T3, -1 = single tool

bool greenON = true;
bool greenOFF = false;

uint8_t thePollTime = 10;  // seconds between printer polls

float savedTotalDuration = 0.0;  // save the total duration so it doesn't get nop'd out

float toolheadX = 0, toolheadY = 0, toolheadZ = 0, toolheadE = 0;  // for checking against no printer movement
int16_t curLayer = 0, totalLayers = 0;  // layer being printed, of total

// ---------------- PRINTER STATE MACHINE ----------------
typedef enum {
  STATE_IDLE,      // standby - printer on but doing nothing
  STATE_PREP,      // printing flag set but printDuration == 0 (heating/levelling/homing/filament)
  STATE_PRINTING,  // printDuration > 0 - actual print in progress
  STATE_COMPLETE,  // just transitioned from PRINTING to IDLE
  STATE_FAILED     // cancelled or error
} PrinterState;

PrinterState currentState = STATE_IDLE;
PrinterState lastState = STATE_IDLE;

bool showSleep = false;
bool showIdle = false;
bool justFinished = false;
uint32_t finishedAt = 0;
String thePrintFileRaw;  // full untruncated path, used only for thumbnail fetch
#define FINISHED_DISPLAY_MS 30000
#define HTTP_CONNECT_TIMEOUT 2000   // ms - increase if on printer is on WiFi
#define HTTP_RESPONSE_TIMEOUT 3000  // ms

// ---------------- PRINTER POLLING TASK (core 0) ----------------
struct PrinterData {
  String name;   // "" = no printer
  bool ok;
  String state;
  String file;   // full path
  float progress, nozzleTemp, nozzleTarget, bedTemp, bedTarget, printDuration, totalDuration;
  float toolX, toolY, toolZ, toolE;
  float chamberTemp, chamberTarget;
  uint8_t exhaustFan, recircFan;
  int8_t tool;   // active tool, -1 = single tool
  int16_t layer, layers;  // slicer's layer info, 0 = none
  uint32_t seq;  // bumped after every poll
};

PrinterData sharedData;
uint32_t lastSeq = 0;
SemaphoreHandle_t dataMutex;      // shared data, printerIP/Port, thumbnail
TaskHandle_t netTaskHandle;
bool netReset = false;            // settings changed
String thumbRequest = "";
volatile bool thumbDone = false;

#define NET_POLL_NOW 0x01
#define NET_THUMB 0x02
#define NET_STATS 0x04
#define NET_STACK 12288
#define SETUP_GAP_MS 3000  // between setup requests
#define SETUP_TRIES 3

// ---------------- SCREEN SAVER ----------------
#define matrixTopY 48
#define MATRIX_COLS 20   // 12px wide
#define MATRIX_ROWS 17   // 16px high
#define MATRIX_FRAME_MS 50

struct MatrixDrop {
  int16_t head;   // negative = waiting
  uint8_t len;
  uint8_t speed;  // frames per row
  uint8_t tick;
};
MatrixDrop drops[MATRIX_COLS];
bool saverOn = false;
uint32_t offlineSince = 0;

// ---------------- CLOCK ----------------
uint8_t lastSecond = 99;
uint8_t lastMinute, lastHour, lastDay, lastMonth;
uint16_t lastYear, myYear;
uint8_t myHour, myMinute, mySecond, my24Hour, myDay, myMonth, myWeekDay;
bool colonBlink = false;
bool activeETA = false;
uint16_t etaHH, etaMM;

// Web server
WebServer server(80);

// ---------------- FORWARD DECLARATIONS ----------------
void handlePrinterOffLine();
void drawBmp(fs::FS &fs, const char *filename, int16_t x, int16_t y);
uint16_t read16(fs::File &f);
uint32_t read32(fs::File &f);
void handle_ClockDisplay();
void handleGaugeHeadings();
void handleGauge(uint8_t whichGauge, int16_t gaugeValue);
void setRGB(bool redLevel, bool greenLevel, bool blueLevel);
void netTask(void *param);
String fetchPrinterName(const String &base, String &fluidd);
String cleanNetName(const String &s);
void applyNetName(const String &fluidd);
void drawFitted(String s, int16_t y);
String buildQueryURL(const String &base);
void serviceThumbnail(const String &ip, const String &port);
uint8_t *fetchThumbnail(const String &ip, const String &port, const String &rawPath, int &len);
void handlePrinterData();
void applyPrinterData(const PrinterData &d);
void requestThumbnail(const String &rawPath);
void handleThumbnail();
void handleThumbLayers(bool full);
bool drawThumbnail(uint8_t *buf, int len);
void handleScreenSaver();
void resetDrop(MatrixDrop &m);
void drawMatrixCell(uint8_t col, int16_t row, uint16_t color);
void handleTimeUsed();
void handlePrintFailed();
void handleETA();
void drawChamber();
void drawFans();
void drawFan(const char *label, uint8_t percent, int16_t y);
void handleSerial();
void estimateTimeRemaining(float elapsedSeconds, float percentComplete, char *result);
bool fetchPrinterData(const String &url, PrinterData &d);
String lastJobStatus(const String &base);  // Moonraker history: how the last job ended
PrinterState determinePrinterState();
void updatePrinterDisplay(PrinterState state);
void handlePrinterStatus();
void configModeCallback(WiFiManager *myWiFiManager);
String SendHTML(String savedPopup = "");
String buildSavedPopup();
void handlePrinterUpdate();
String getPrinterSetup();
void writeSettings();
void readSettings();
void readSettingsFile();
String extractFileName(const String &path, bool withExt);
void drawFileName();
void handleWifiReset();
void redirectHome();
void drawWiFiQuality();
int8_t getWifiQuality();
void handle_OnConnect();
void drawVersionString();
int pngDraw(PNGDRAW *pDraw);
bool fetchPrinterLimits(const String &base);          // get the printers default limits
bool fetchPrinterObjects(const String &base);         // chamber sensor, extra tools
void runSetupStep(const String &base, uint8_t &step, uint8_t &tries, TickType_t &at);
String ntfyServerDisplay();                           // cleans up the URL for local host server
void beginHTTP(HTTPClient &http, const String &url);  // timeouts for http
void handleTouch();
void openStats();
void closeStats();
void drawStatsValues();
void drawStatsBar();
void restoreScreen();
String fmtDuration(float secs);
void serviceStats(const String &base, bool online);
bool fetchStats(const String &base, PrintStats &s);
bool fetchJobCounts(const String &base, PrintStats &s);

// ============================================================
//  VERSION STRING
// ============================================================
void drawVersionString() {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(VERSION) + " @2026 - Wabbit Wanch Design", 120, versionY, 2);
}

// ============================================================
//  SETUP
// ============================================================
void handle_OnConnect() {
  server.send(200, "text/html", SendHTML(server.hasArg("saved") ? buildSavedPopup() : ""));
}

void setup() {
  Serial.begin(115200);

  tft.init();
  tft.invertDisplay(false);  // off until the settings are loaded (invertColours); don't rely on whichever User_Setup.h is in the library
  tft.setRotation(0);

  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  touchscreen.begin(touchscreenSPI);
  touchscreen.setRotation(0);

#ifdef FORMAT_LittleFS
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Formatting LittleFS, please wait...", 120, 160, 2);
  LittleFS.format();
  ESP.restart();
#endif

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS init failed!");
    while (1) yield();
  }
  Serial.println("LittleFS ready.");

  readSettings();  // early, so an inverted panel is right from the WiFi setup screen on
  tft.invertDisplay(invertColours);
  loadStats();  // last saved totals

  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);
  setRGB(0, 0, 0);

  WiFiManager wifiManager;
  wifiManager.setHostname(netName);
  wifiManager.setAPCallback(configModeCallback);
  wifiManager.setBreakAfterConfig(true);
  wifiManager.setConfigPortalTimeout(PORTAL_TIMEOUT_MINUTES * 60);  // router may still be booting after a power cut
  if (!wifiManager.autoConnect(hostNameCYD)) {
    delay(3000);
    ESP.restart();
    delay(5000);
  }
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  WiFi.hostname(netName);
  MDNS.begin(netName);

  server.on("/", handle_OnConnect);
  server.on("/updatePrinterInfo", handlePrinterUpdate);
  server.on("/wifiReset", handleWifiReset);
  server.on("/maintDone", handleMaintDone);
  server.begin();
  MDNS.addService("http", "tcp", 80);

  tft.fillScreen(TFT_BLACK);
  drawVersionString();

  udp.begin(localPort);
  syncTime();

  if (checkTimezoneOffsets()) writeSettings();

  dataMutex = xSemaphoreCreateMutex();
  ntfyQueue = xQueueCreate(4, sizeof(NtfyMsg));
  offlineSince = millis();
  xTaskCreatePinnedToCore(netTask, "netTask", NET_STACK, NULL, 1, &netTaskHandle, 0);  // printer polling on core 0
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
  static time_t prevDisplay = 0;
  static uint8_t lastSyncHour = 99;

  handleSerial();

  utc = now();

  if (utc != prevDisplay) {
    prevDisplay = utc;
    handle_ClockDisplay();
    maintUpdate();  // service due?
  }

  if (statsDueAt && millis() - statsDueAt >= STATS_AFTER_MS) {  // print ended: save the new totals
    statsDueAt = 0;
    xTaskNotify(netTaskHandle, NET_STATS, eSetBits);
  }

  uint8_t currentHour = hour(toLocal(utc));
  if (currentHour != lastSyncHour) {
    syncTime();
    lastSyncHour = currentHour;
  }

  // ── time zone check, a random second 2:00-2:30 local (catches a clock change) ──
  static uint16_t tzCheckSecs = random(1800);  // seconds after 2:00
  static uint8_t tzCheckDay = 0;
  time_t localNow = toLocal(utc);
  if (hour(localNow) == 2 && minute(localNow) * 60 + second(localNow) >= tzCheckSecs && day(localNow) != tzCheckDay) {
    tzCheckDay = day(localNow);  // once a night, even if a fall back repeats 2 AM
    tzCheckSecs = random(1800);
    if (checkTimezoneOffsets()) writeSettings();
  }

  handleTouch();  // tap for stats
  handlePrinterData();  // pick up the latest poll
  handleThumbnail();  // draw a downloaded thumbnail
  handleScreenSaver();  // Matrix rain when offline

  server.handleClient();
}

// ============================================================
//  WIFI QUALITY BAR GRAPH
// ============================================================
void drawWiFiQuality() {
  const byte numBars = 5;
  const byte barWidth = 3;
  const byte barHeight = 20;
  const byte barSpace = 1;
  const uint16_t barXPosBase = SCREEN_W - 25;
  const byte barYPosBase = 20;
  const uint16_t barColor = TFT_YELLOW;
  const uint16_t barBackColor = TFT_DARKGREY;

  int8_t quality = getWifiQuality();

  for (int8_t i = 0; i < numBars; i++) {
    byte barSpacer = i * barSpace;
    byte tempBarHeight = (barHeight / numBars) * (i + 1);
    for (int8_t j = 0; j < tempBarHeight; j++) {
      for (byte ii = 0; ii < barWidth; ii++) {
        byte nextBarThreshold = (i + 1) * (100 / numBars);
        byte currentBarThreshold = i * (100 / numBars);
        byte currentBarIncrements = (barHeight / numBars) * (i + 1);
        float rangePerBar = (100 / numBars);
        float currentBarStrength;
        if ((quality > currentBarThreshold) && (quality < nextBarThreshold)) {
          currentBarStrength = ((quality - currentBarThreshold) / rangePerBar) * currentBarIncrements;
        } else if (quality >= nextBarThreshold) {
          currentBarStrength = currentBarIncrements;
        } else {
          currentBarStrength = 0;
        }
        if (j < currentBarStrength) {
          tft.drawPixel((barXPosBase + barSpacer + ii) + (barWidth * i), barYPosBase - j, barColor);
        } else {
          tft.drawPixel((barXPosBase + barSpacer + ii) + (barWidth * i), barYPosBase - j, barBackColor);
        }
      }
    }
  }
}

int8_t getWifiQuality() {
  int32_t dbm = WiFi.RSSI();
  if (dbm <= -100) return 0;
  else if (dbm >= -50) return 100;
  else return 2 * (dbm + 100);
}

// ============================================================
//  CLOCK DISPLAY  (WabbitWeather style, NotoSansBold36)
// ============================================================
void handle_ClockDisplay() {
  char buffer[24];
  uint8_t theHour;

  time_t utc = now();
  time_t localTime = toLocal(utc);

  myHour = hourFormat12(localTime);
  my24Hour = hour(localTime);
  myMinute = minute(localTime);
  mySecond = second(localTime);
  myDay = day(localTime);
  myMonth = month(localTime);
  myYear = year(localTime);

  uint8_t xpos = (SCREEN_W / 2) - 1;

  tft.loadFont(AA_FONT_LARGE, LittleFS);
  tft.setTextDatum(BC_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);

  theHour = (show24HR) ? my24Hour : myHour;

  if (colonBlink == false) {
    sprintf(buffer, " %2u:%02u ", theHour, myMinute);
  } else {
    sprintf(buffer, " %2u %02u ", theHour, myMinute);
  }
  colonBlink = !colonBlink;

  tft.setTextPadding(tft.textWidth(" 44:44 "));
  tft.drawString(buffer, xpos, clockBottomY);
  tft.setTextPadding(0);
  tft.unloadFont();

  // Save for next pass
  lastSecond = mySecond;
  lastMinute = myMinute;
  lastHour = my24Hour;
  lastDay = myDay;
  lastYear = myYear;
  lastMonth = myMonth;

  if (mySecond == (thePollTime + 5)) {
    drawWiFiQuality();
  }
}

// ============================================================
//  GAUGE HEADINGS
// ============================================================
void handleGaugeHeadings() {
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(BC_DATUM);
  tft.drawString(strNozzle, 40, headingY, 2);
  tft.drawString(strProgress, 120, headingY, 2);
  tft.drawString(strBed, 200, headingY, 2);
}

// ============================================================
//  GAUGE DRAW
// ============================================================
uint16_t arcEnd(int16_t value, uint16_t maxValue) {  // 40-320, never into the bottom gap
  if (maxValue == 0 || value <= 0) return 40;
  if (value >= maxValue) return 320;
  return 40 + (uint32_t)value * 280 / maxValue;
}

void handleGauge(uint8_t whichGauge, int16_t gaugeValue) {
  uint16_t theMove;
  tft.setTextDatum(MC_DATUM);

  switch (whichGauge) {
    case nozzleGauge:
      theMove = arcEnd(gaugeValue, maxNozzleTemp);
      tft.drawSmoothArc(40, gaugeY, 32, 22, 40, 320, TFT_DARKGREY, TFT_BLACK, false);
      if (theMove > 40) tft.drawSmoothArc(40, gaugeY, 32, 22, 40, theMove, TFT_GREEN, TFT_DARKGREY, false);  // 40-40 draws a full ring
      tft.fillCircle(40, gaugeY, 20, TFT_BLACK);
      tft.setTextColor((nozzleTarget != 0) ? TFT_RED : TFT_WHITE, TFT_BLACK);
      tft.drawString(String(gaugeValue), 40, dataY, 2);
      if (activeTool >= 0) {  // multi-tool printers only
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString("T" + String(activeTool + 1), 40, toolLabelY, 2);
      }
      break;

    case progressGauge:
      theMove = arcEnd(gaugeValue, 100);
      tft.drawSmoothArc(120, gaugeY, 32, 22, 40, 320, TFT_DARKGREY, TFT_BLACK, false);
      if (theMove > 40) {
        tft.drawSmoothArc(120, gaugeY, 32, 22, 40, theMove, TFT_GREEN, TFT_DARKGREY, false);
      }
      tft.fillCircle(120, gaugeY, 20, TFT_BLACK);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(String(gaugeValue) + "%", 120, dataY, 2);
      break;

    case bedGauge:
      theMove = arcEnd(gaugeValue, maxBedTemp);
      tft.drawSmoothArc(200, gaugeY, 32, 22, 40, 320, TFT_DARKGREY, TFT_BLACK, false);
      if (theMove > 40) tft.drawSmoothArc(200, gaugeY, 32, 22, 40, theMove, TFT_GREEN, TFT_DARKGREY, false);  // 40-40 draws a full ring
      tft.fillCircle(200, gaugeY, 20, TFT_BLACK);
      tft.setTextColor((bedTarget != 0) ? TFT_RED : TFT_WHITE, TFT_BLACK);
      tft.drawString(String(gaugeValue), 200, dataY, 2);
      break;
  }
}

// ============================================================
//  RGB LED
// ============================================================
void setRGB(bool redLevel, bool greenLevel, bool blueLevel) {
  digitalWrite(RED_PIN, !redLevel);
  digitalWrite(GREEN_PIN, !greenLevel);
  digitalWrite(BLUE_PIN, !blueLevel);
}

// ============================================================
//  PRINTER OFFLINE SCREEN
// ============================================================
void handlePrinterOffLine() {
  if (printerName == "") {
    if (showSleep == false) {
      tft.fillRect(0, belowClockY, 239, SCREEN_H - belowClockY, TFT_BLACK);
      drawBmp(LittleFS, OFFLINE_IMAGE, 27, belowClockY + 4);
      xSemaphoreTake(dataMutex, portMAX_DELAY);
      String ipaddress = String(netName) + " " + WiFi.localIP().toString();
      xSemaphoreGive(dataMutex);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.setTextDatum(BC_DATUM);
      tft.drawString(ipaddress, 120, versionY - 16, 2);
      drawVersionString();  // programmer info
      showSleep = true;
      offlineSince = millis();
    }
  } else {
    tft.fillRect(0, belowClockY, 239, SCREEN_H - belowClockY, TFT_BLACK);
    tft.loadFont(AA_FONT_SMALL, LittleFS);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setTextDatum(BC_DATUM);
    drawFitted(printerName, printerNameY);  // centred, or cut to fit
    tft.unloadFont();
    handleGaugeHeadings();
    drawVersionString();
  }
}

// ============================================================
//  SCREEN SAVER — Matrix rain below the clock
// ============================================================
void handleScreenSaver() {
#if SCREENSAVER_MINUTES > 0
  static uint32_t lastFrame = 0;
  if (statsOn) return;

  if (!saverOn) {
    if (printerName == "" && showSleep
        && millis() - offlineSince >= SCREENSAVER_MINUTES * 60000UL) {
      tft.fillRect(0, belowClockY, 239, SCREEN_H - belowClockY, TFT_BLACK);
      for (uint8_t c = 0; c < MATRIX_COLS; c++) resetDrop(drops[c]);  // random start, length, speed
      saverOn = true;
    }
    return;
  }

  if (millis() - lastFrame < MATRIX_FRAME_MS) return;
  lastFrame = millis();

  for (uint8_t c = 0; c < MATRIX_COLS; c++) {
    MatrixDrop &m = drops[c];
    if (++m.tick < m.speed) continue;
    m.tick = 0;
    m.head++;
    drawMatrixCell(c, m.head, TFT_WHITE);  // head
    drawMatrixCell(c, m.head - 1, TFT_GREEN);  // trail
    drawMatrixCell(c, m.head - m.len / 2, TFT_DARKGREEN);  // fade
    drawMatrixCell(c, m.head - m.len, TFT_BLACK);  // erase tail
    if (m.head - m.len >= MATRIX_ROWS) resetDrop(m);  // start over
  }
#endif
}

void resetDrop(MatrixDrop &m) {
  m.head = -random(1, 40);
  m.len = random(6, 14);
  m.speed = random(1, 4);
  m.tick = 0;
}

void drawMatrixCell(uint8_t col, int16_t row, uint16_t color) {
  static const char glyphs[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ$+-*/=<>#";
  if (row < 0 || row >= MATRIX_ROWS) return;
  int16_t x = col * 12;
  int16_t y = matrixTopY + row * 16;
  tft.fillRect(x, y, 11, 16, TFT_BLACK);
  if (color == TFT_BLACK) return;
  tft.setTextColor(color);
  tft.drawChar(glyphs[random(sizeof(glyphs) - 1)], x + 1, y, 2);
}

// ============================================================
//  HTTP HELPER
// ============================================================
void beginHTTP(HTTPClient &http, const String &url) {
  http.setConnectTimeout(HTTP_CONNECT_TIMEOUT);
  http.setTimeout(HTTP_RESPONSE_TIMEOUT);
  http.begin(url);
}

// ============================================================
//  PRINTER POLLING TASK (core 0) - no TFT or LittleFS here
// ============================================================
void netTask(void *param) {
  PrinterData d = {};
  uint8_t failCount = 0;
  uint8_t setupStep = 0;  // 1 = objects, 2 = limits, 0 = done
  uint8_t setupTries = 0;
  TickType_t setupAt = 0;
  bool thumbPending = false;  // thumbnail waits for setup

  for (;;) {
    TickType_t cycleStart = xTaskGetTickCount();

    xSemaphoreTake(dataMutex, portMAX_DELAY);
    String ip = printerIP;
    String port = printerPort;
    bool reset = netReset;
    netReset = false;
    xSemaphoreGive(dataMutex);
    String base = "http://" + ip + ":" + port;

    if (reset) {
      d.name = "";
      failCount = 0;
      hasChamber = false;
      chamberSensorName = "";
      hasPurifier = false;
      hasQidiExhaust = false;
      extraExtruders = "";
      setupStep = 0;
      thumbPending = false;
    }

    if (d.name == "") {
      setupStep = 0;
      String fluidd;
      d.name = fetchPrinterName(base, fluidd);  // Fluidd name, else hostname
      if (d.name != "") {  // found: rest of setup follows on its own timer
        applyNetName(fluidd);
        setupStep = 1;
        setupTries = 0;
        setupAt = xTaskGetTickCount() + pdMS_TO_TICKS(SETUP_GAP_MS);
      }
    }

    d.ok = false;
    if (d.name != "") {
      String prevState = d.state;
      d.ok = fetchPrinterData(buildQueryURL(base), d);  // status query
      if (d.ok) {
        failCount = 0;  // reset on success
        if (d.state == "standby" && (prevState == "printing" || prevState == "paused")) {  // missed how it ended
          String st = lastJobStatus(base);
          if (st == "cancelled") d.state = "cancelled";
          else if (st == "error" || st == "klippy_shutdown" || st == "interrupted") d.state = "error";
        }
      } else {
        failCount++;
        Serial.println("fetchPrinterData failed - count: " + String(failCount));
        if (failCount >= 3) {  // 3 consecutive failures (~30 seconds) before giving up
          failCount = 0;
          d.name = "";
        }
      }
    }

    xSemaphoreTake(dataMutex, portMAX_DELAY);
    if (!netReset) {
      d.seq = sharedData.seq + 1;
      sharedData = d;
    }
    xSemaphoreGive(dataMutex);

    NtfyMsg msg;
    while (xQueueReceive(ntfyQueue, &msg, 0) == pdTRUE) ntfyPost(msg);  // send queued ntfy messages

    TickType_t nextPoll = cycleStart + pdMS_TO_TICKS(thePollTime * 1000UL);
    for (;;) {
      TickType_t ticks = xTaskGetTickCount();
      if (setupStep && d.name != "" && (int32_t)(setupAt - ticks) <= 0) {
        runSetupStep(base, setupStep, setupTries, setupAt);
        if (!setupStep && thumbPending) {  // setup done, fetch the waiting thumbnail
          thumbPending = false;
          serviceThumbnail(ip, port);
        }
        if (!setupStep) serviceStats(base, true);  // fresh totals to save
        continue;
      }
      if ((int32_t)(nextPoll - ticks) <= 0) break;
      TickType_t wake = nextPoll;
      if (setupStep && d.name != "" && (int32_t)(setupAt - wake) < 0) wake = setupAt;
      uint32_t bits = 0;
      if (xTaskNotifyWait(0, UINT32_MAX, &bits, wake - ticks) == pdFALSE) continue;  // timed out, recheck
      if (bits & NET_THUMB) {
        if (setupStep && d.name != "") thumbPending = true;
        else serviceThumbnail(ip, port);  // download the requested thumbnail
      }
      if (bits & NET_STATS) serviceStats(base, d.name != "");
      if (bits & NET_POLL_NOW) break;
    }
  }
}

// ============================================================
//  LAST JOB STATUS FROM MOONRAKER HISTORY
// ============================================================
String lastJobStatus(const String &base) {
  HTTPClient http;
  beginHTTP(http, base + "/server/history/list?limit=1&order=desc");
  if (http.GET() != 200) {  // no history component: treat as completed
    http.end();
    return "";
  }
  JsonDocument filter;
  filter["result"]["jobs"][0]["status"] = true;
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, http.getString(), DeserializationOption::Filter(filter));
  http.end();
  if (error) return "";
  String status = doc["result"]["jobs"][0]["status"] | "";
  Serial.println("Last job: " + status);
  return status;
}

// ============================================================
//  FIND PRINTER NAME
// ============================================================
String fetchPrinterName(const String &base, String &fluidd) {
  String name = "";
  fluidd = "";
  if (WiFi.status() == WL_CONNECTED) {
    setRGB(0, greenON, 0);
    HTTPClient http;
    beginHTTP(http, base + printerINFO);
    int httpCode = http.GET();
    if (httpCode == 200) {
      String payload = http.getString();
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, payload);
      if (!error) {
        name = doc["result"]["hostname"] | "";
      }
    }
    http.end();
    if (name != "") {  // printer is up, use the name set in Fluidd if there is one
      beginHTTP(http, base + "/server/database/item?namespace=fluidd&key=uiSettings.general.instanceName");
      if (http.GET() == 200) {
        JsonDocument doc;
        if (!deserializeJson(doc, http.getString())) {
          fluidd = doc["result"]["value"] | "";
          fluidd.trim();
          if (fluidd != "") name = fluidd;
        }
      }
      http.end();
    }
    setRGB(0, greenOFF, 0);
  }
  return name;
}

// Fluidd name as a hostname: letters, digits and dashes, max 32
String cleanNetName(const String &s) {
  String out = "";
  for (char c : s) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out += c;
    else if ((c == ' ' || c == '-' || c == '_') && out.length() && !out.endsWith("-")) out += '-';
    if (out.length() >= 32) break;
  }
  while (out.endsWith("-")) out.remove(out.length() - 1);
  return out;
}

// CYD goes by the Fluidd name on the network (eve.local), else KlippyMon (netTask)
void applyNetName(const String &fluidd) {
  String want = cleanNetName(fluidd);
  if (want == "") want = hostNameCYD;
  if (want.equalsIgnoreCase(netName)) return;
  if (want != hostNameCYD) {
    IPAddress ip = MDNS.queryHost(want, 1500);
    if (ip != IPAddress(0, 0, 0, 0) && ip != WiFi.localIP()) {  // printer already uses it
      Serial.println(want + ".local is taken by " + ip.toString());
      want = hostNameCYD;
      if (want.equalsIgnoreCase(netName)) return;
    }
  }
  MDNS.end();
  MDNS.begin(want.c_str());
  MDNS.addService("http", "tcp", 80);
  WiFi.setHostname(want.c_str());  // router sees it on the next connect
  Preferences p;
  p.begin("klippymon", false);
  p.putString("netName", want);
  p.end();
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  strlcpy(netName, want.c_str(), sizeof(netName));
  xSemaphoreGive(dataMutex);
  Serial.println("Network name: " + want + ".local");
}

// ============================================================
//  PHASE 1 — FETCH & PARSE
// ============================================================
bool fetchPrinterData(const String &url, PrinterData &d) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost");
    return false;
  }
  setRGB(0, greenON, 0);
  HTTPClient http;
  beginHTTP(http, url);
  int httpCode = http.GET();

  if (httpCode != 200) {
    http.end();
    setRGB(0, greenOFF, 0);
    return false;
  }

  String payload = http.getString();
  http.end();
  setRGB(0, greenOFF, 0);

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, payload);
  if (error) {
    Serial.println("JSON Error");
    return false;
  }

  d.bedTarget = doc["result"]["status"]["heater_bed"]["target"] | 0.0;
  d.state = doc["result"]["status"]["print_stats"]["state"] | "unknown";
  String tool = doc["result"]["status"]["toolhead"]["extruder"] | "extruder";  // active tool
  if (!doc["result"]["status"][tool.c_str()].is<JsonObject>()) tool = "extruder";
  d.nozzleTemp = doc["result"]["status"][tool.c_str()]["temperature"] | 0.0;
  d.nozzleTarget = doc["result"]["status"][tool.c_str()]["target"] | 0.0;
  d.tool = (extraExtruders.length() == 0) ? -1 : (tool == "extruder") ? 0 : tool.substring(8).toInt();
  d.bedTemp = doc["result"]["status"]["heater_bed"]["temperature"] | 0.0;
  d.printDuration = doc["result"]["status"]["print_stats"]["print_duration"] | 0.0;
  d.totalDuration = doc["result"]["status"]["print_stats"]["total_duration"] | 0.0;
  d.progress = doc["result"]["status"]["display_status"]["progress"] | 0.0;
  d.file = doc["result"]["status"]["print_stats"]["filename"] | "";
  d.layer = doc["result"]["status"]["print_stats"]["info"]["current_layer"] | 0;
  d.layers = doc["result"]["status"]["print_stats"]["info"]["total_layer"] | 0;

  JsonArray toolheadPos = doc["result"]["status"]["toolhead"]["position"];
  if (!toolheadPos.isNull() && toolheadPos.size() >= 4) {
    d.toolX = toolheadPos[0];
    d.toolY = toolheadPos[1];
    d.toolZ = toolheadPos[2];
    d.toolE = toolheadPos[3];
  }

  if (hasChamber && chamberSensorName.length() > 0 && doc["result"]["status"].containsKey(chamberSensorName.c_str())) {
    d.chamberTemp = doc["result"]["status"][chamberSensorName.c_str()]["temperature"] | 0.0;
    d.chamberTarget = doc["result"]["status"][chamberSensorName.c_str()]["target"] | 0.0;
  }

  JsonObject purifier = doc["result"]["status"]["purifier"];  // zero if absent
  d.exhaustFan = lround((purifier["exhaust_fan"]["speed"] | 0.0) * 100);
  d.recircFan = lround((purifier["inner_fan"]["speed"] | 0.0) * 100);
  if (hasQidiExhaust) {
    d.exhaustFan = lround((doc["result"]["status"]["output_pin fan3"]["value"] | 0.0) * 100);
    d.recircFan = lround((doc["result"]["status"]["output_pin fan2"]["value"] | 0.0) * 100);  // shown as AUX
  }

  return true;
}

// ============================================================
//  NEW PRINTER DATA FROM netTask
// ============================================================
void handlePrinterData() {
  if (statsOn || sharedData.seq == lastSeq) return;  // stats showing: catch up after

  PrinterData d;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  d = sharedData;
  lastSeq = d.seq;
  xSemaphoreGive(dataMutex);

  if (d.name == "") {
    if (printerName != "") {  // just went offline
      printerName = "";
      tft.fillRect(0, belowClockY, 239, SCREEN_H - belowClockY, TFT_BLACK);
      drawVersionString();
      showSleep = false;
      showIdle = false;
      justFinished = false;  // idle image on next power-up
    }
    handlePrinterOffLine();  // Asleep screen
    return;
  }

  if (printerName == "") {  // just found
    printerName = d.name;
    Serial.println(printerName);
    lastBedTemp = 0;
    lastNozzleTemp = 0;
    lastProgress = 0;
    saverOn = false;
    handlePrinterOffLine();  // draw the printer screen
  }

  if (d.ok) {
    applyPrinterData(d);  // copy into the display globals
    handlePrinterStatus();  // state, gauges, ETA
  }
}

void applyPrinterData(const PrinterData &d) {
  nozzleTarget = d.nozzleTarget;
  bedTarget = d.bedTarget;
  printState = d.state;
  nozzleTemp = d.nozzleTemp;
  bedTemp = d.bedTemp;
  printDuration = d.printDuration;
  totalDuration = d.totalDuration;
  if (totalDuration > 0) savedTotalDuration = totalDuration;
  progress = d.progress;
  curLayer = d.layer;
  totalLayers = d.layers;
  toolheadX = d.toolX;
  toolheadY = d.toolY;
  toolheadZ = d.toolZ;
  toolheadE = d.toolE;
  chamberTemp = d.chamberTemp;
  chamberTarget = d.chamberTarget;
  exhaustFan = d.exhaustFan;
  recircFan = d.recircFan;
  if (d.tool != activeTool) {
    activeTool = d.tool;
    lastNozzleTemp = 9999;  // redraw gauge with new tool
  }

  if (thePrintFile == "" && printState != "standby" && printState != "complete"
      && printState != "canceled" && printState != "cancelled"
      && printState != "error") {
    if (d.file != "") {
      thePrintFileRaw = d.file;
      thePrintFile = extractFileName(d.file, false);
    }
  }
}

// ============================================================
//  FETCH PRINTER TEMP LIMITS FROM KLIPPER CONFIG
// ============================================================
bool fetchPrinterLimits(const String &base) {
  HTTPClient http;
  beginHTTP(http, base + "/printer/objects/query?configfile=config");  // config section only, no settings copy
  http.useHTTP10(true);  // no chunking, so it can be parsed as it arrives
  int httpCode = http.GET();
  if (httpCode != 200) {
    Serial.printf("Printer limits failed: %d\n", httpCode);
    http.end();
    return false;
  }
  JsonDocument filter;  // keep only the two max_temps
  filter["result"]["status"]["configfile"]["config"]["extruder"]["max_temp"] = true;
  filter["result"]["status"]["configfile"]["config"]["heater_bed"]["max_temp"] = true;
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (error) {
    Serial.printf("Printer limits JSON error: %s\n", error.c_str());
    return false;
  }
  String nozzle = doc["result"]["status"]["configfile"]["config"]["extruder"]["max_temp"] | "350";
  String bed = doc["result"]["status"]["configfile"]["config"]["heater_bed"]["max_temp"] | "120";
  maxNozzleTemp = nozzle.toInt();
  maxBedTemp = bed.toInt();
  Serial.println("Max temps: " + nozzle + " / " + bed);
  return true;
}

// ============================================================
//  FIND CHAMBER SENSOR AND EXTRA TOOLS
// ============================================================
bool fetchPrinterObjects(const String &base) {
  HTTPClient http;
  beginHTTP(http, base + "/printer/objects/list");
  http.useHTTP10(true);
  int httpCode = http.GET();
  if (httpCode != 200) {
    Serial.printf("Printer objects failed: %d\n", httpCode);
    http.end();
    return false;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, http.getStream());
  http.end();
  if (error) {
    Serial.printf("Printer objects JSON error: %s\n", error.c_str());
    return false;
  }
  hasChamber = false;
  chamberSensorName = "";
  hasPurifier = false;
  hasQidiExhaust = false;
  bool hasFan3 = false, hasHot = false;  // both = QIDI
  extraExtruders = "";
  for (JsonVariant obj : doc["result"]["objects"].as<JsonArray>()) {
    String name = obj.as<String>();
    if (!hasChamber && (name == "heater_generic hot" || name == "heater_generic chamber" || name == "heater_generic Chamber" || name == "temperature_sensor chamber" || name == "temperature_sensor Chamber" || name == "temperature_sensor chamber_temp" || name == "temperature_sensor cavity")) {
      chamberSensorName = name;
      hasChamber = true;
    }
    if (name == "purifier") hasPurifier = true;
    if (name == "output_pin fan3") hasFan3 = true;
    if (name == "heater_generic hot") hasHot = true;
    if (name.length() > 8 && name.startsWith("extruder") && isDigit(name[8])) extraExtruders += "&" + name;  // extruder1, extruder2...
  }
  hasQidiExhaust = hasFan3 && hasHot;
  Serial.println("Chamber: " + (hasChamber ? chamberSensorName : String("none")) + ", extra tools:" + extraExtruders);
  return true;
}

// one setup request at a time, SETUP_GAP_MS apart, so a busy printer isn't swamped
void runSetupStep(const String &base, uint8_t &step, uint8_t &tries, TickType_t &at) {
  bool ok = (step == 1) ? fetchPrinterObjects(base) : fetchPrinterLimits(base);
  if (ok || ++tries >= SETUP_TRIES) {  // done, or give up and keep the defaults
    step = (step == 1) ? 2 : 0;
    tries = 0;
  }
  at = xTaskGetTickCount() + pdMS_TO_TICKS(SETUP_GAP_MS);
}

// ============================================================
//  TOTAL TIME USED (shown at print end)
// ============================================================
void handleTimeUsed() {
  char buffer[30];
  int32_t totalSecs = (int32_t)savedTotalDuration;
  int hrs = totalSecs / 3600;
  int mins = (totalSecs % 3600) / 60;

  if (thePrintFile != "") finishedFile = thePrintFile;  // kept for a redraw after stats
  finishedOK = true;
  tft.fillRect(0, statusZoneY, 239, statusZoneH, TFT_BLACK);
  drawBmp(LittleFS, SUCCESS_IMAGE, graphicX, graphicY);

  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.setTextDatum(BC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  if (hrs != 0) {
    sprintf(buffer, "%s: %1u:%02u %s", strTotal, hrs, mins, strHrs);
  } else {
    sprintf(buffer, "%s: %u %s", strTotal, mins, strMins);
  }
  tft.drawString(buffer, 120, endTimeY);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  drawFitted(finishedFile, filenameY);  // centred, or cut to fit
  tft.unloadFont();

  justFinished = true;
  showIdle = true;
}

// ============================================================
//  PRINT CANCELLED OR FAILED
// ============================================================
void handlePrintFailed() {
  if (thePrintFile != "") finishedFile = thePrintFile;  // kept for a redraw after stats
  finishedOK = false;
  tft.fillRect(0, statusZoneY, 239, statusZoneH, TFT_BLACK);
  drawBmp(LittleFS, finishedCancelled ? CANCEL_IMAGE : FAILURE_IMAGE, graphicX + 7, graphicY + 7);  // 96 px, centred like Idle

  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.setTextDatum(BC_DATUM);
  tft.setTextColor(finishedCancelled ? TFT_ORANGE : TFT_RED, TFT_BLACK);
  tft.drawString(finishedCancelled ? strPrintCancelled : strPrintFailed, 120, endTimeY);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  drawFitted(finishedFile, filenameY);  // centred, or cut to fit
  tft.unloadFont();

  justFinished = true;
  showIdle = true;
}

// ============================================================
//  ESTIMATE TIME REMAINING
// ============================================================
void estimateTimeRemaining(float elapsedSeconds, float percentComplete, char *result) {
  if (percentComplete <= 0.0f || percentComplete > 100.0f) {
    snprintf(result, 16, "--:--");
    return;
  }
  float totalEstimated = elapsedSeconds / (percentComplete / 100.0f);
  float remainingSeconds = totalEstimated - elapsedSeconds;
  if (remainingSeconds < 0) remainingSeconds = 0;

  unsigned long remaining = (unsigned long)remainingSeconds;
  etaHH = remaining / 3600;
  etaMM = (remaining % 3600) / 60;
  snprintf(result, 16, "%02u:%02u", etaHH, etaMM);
}

// ============================================================
//  ETA
// ============================================================
void handleETA() {
  if (currentState != STATE_PRINTING) {
    activeETA = false;
    redrawETA = false;
    return;
  }
  static uint16_t lastETAPct = 9999;
  char timeLeft[24];
  uint16_t pct = progressPercent;  // same value the gauge shows
  if (pct != lastETAPct || redrawETA) {  // redrawETA: back from stats
    redrawETA = false;
    lastETAPct = pct;
    estimateTimeRemaining(printDuration, pct, timeLeft);

    if (pct == 0 || pct > 100) {  // no ETA yet, so no finish time
      tft.loadFont(AA_FONT_SMALL, LittleFS);
      tft.setTextDatum(BC_DATUM);
      tft.fillRect(0, endTimeY - 16, 239, 18, TFT_BLACK);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString("ETA: --:--  -  FPT: --:--", 120, endTimeY);
      tft.unloadFont();
      activeETA = true;
      return;
    }

    // Build the end time string
    time_t utc = now();
    time_t localTime = toLocal(utc);
    time_t addSeconds = ((time_t)etaHH * 3600) + ((time_t)etaMM * 60);
    time_t futureTime = localTime + addSeconds;
    uint8_t theHour = (show24HR) ? hour(futureTime) : hourFormat12(futureTime);
    uint8_t theMinute = minute(futureTime);
    bool nextDay = (hour(futureTime) < hour(localTime) && etaHH > 0);

    char endStr[50];

    if (!show24HR) {
      const char *ampm = (hour(futureTime) >= 12) ? "PM" : "AM";
      if (nextDay) {
        sprintf(endStr, "ETA: %s  -  FPT: %u:%02u %s", timeLeft, theHour, theMinute, ampm);
      } else {
        sprintf(endStr, "ETA: %s  -  FPT: %u:%02u %s", timeLeft, theHour, theMinute, ampm);
      }
    } else {
      sprintf(endStr, "ETA: %s  -  FPT: %u:%02u", timeLeft, theHour, theMinute);
    }

    tft.loadFont(AA_FONT_SMALL, LittleFS);
    tft.setTextDatum(BC_DATUM);
    tft.fillRect(0, endTimeY - 16, 239, 18, TFT_BLACK);

    if (nextDay) {
      // Draw ETA part in white
      char etaPart[40];
      sprintf(etaPart, "ETA: %s  -  FPT: ", timeLeft);
      char endPart[16];
      if (!show24HR) {
        const char *ampm = (hour(futureTime) >= 12) ? "PM" : "AM";
        sprintf(endPart, "%u:%02u %s", theHour, theMinute, ampm);
      } else {
        sprintf(endPart, "%u:%02u", theHour, theMinute);
      }
      // Measure ETA part width to position End part
      int16_t etaWidth = tft.textWidth(etaPart);
      int16_t totalWidth = etaWidth + tft.textWidth(endPart);
      int16_t startX = 120 - (totalWidth / 2);
      tft.setTextDatum(BL_DATUM);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(etaPart, startX, endTimeY);
      tft.setTextColor(TFT_RED, TFT_BLACK);
      tft.drawString(endPart, startX + etaWidth, endTimeY);
    } else {
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(endStr, 120, endTimeY);
    }

    tft.unloadFont();
    activeETA = true;
  }
}
// ============================================================
//  PHASE 2 — DETERMINE STATE
// ============================================================
PrinterState determinePrinterState() {
  lastState = currentState;

  // Note: Creality K1/K1 Max reports "cancelled" (British spelling),
  // while standard Klipper/Moonraker reports "canceled".
  if (printState == "canceled" || printState == "cancelled" || printState == "error") {
    if (lastState == STATE_PRINTING || lastState == STATE_PREP || lastState == STATE_FAILED) return STATE_FAILED;
    return STATE_IDLE;  // was already stopped
  }

  if (printState == "standby" || printState == "complete") {  // QIDI/K1 go to standby, others stay at complete
    if (lastState == STATE_PRINTING || lastState == STATE_PREP) {
      return STATE_COMPLETE;
    }
    return STATE_IDLE;
  }

  if (printDuration == 0.0) {
    return STATE_PREP;
  }

  return STATE_PRINTING;
}

// ============================================================
//  SERIAL MONITOR: ? = which CYD is this, reboot = restart
// ============================================================
void handleSerial() {
  static String cmd = "";
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '?') {
      xSemaphoreTake(dataMutex, portMAX_DELAY);
      String name = netName;
      xSemaphoreGive(dataMutex);
      Serial.println("KlippyMon " VERSION " - " + name + " - " + WiFi.localIP().toString());
      cmd = "";
    } else if (c == '\n' || c == '\r') {
      cmd = "";
    } else if (cmd.length() < 16) {
      cmd += (char)tolower(c);
    }
    if (cmd == "reboot") {
      Serial.println("Restarting...");
      Serial.flush();
      ESP.restart();
    }
  }
}

// ============================================================
//  CHAMBER TEMP (left of the picture)
// ============================================================
void drawChamber() {
  if (!hasChamber) return;
  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("CHMBR", chamberX, chamberY);
  tft.fillRect(0, chamberY + 6, 63, 18, TFT_BLACK);  // clear number line only
  tft.setTextColor((chamberTarget > 0) ? TFT_RED : TFT_WHITE, TFT_BLACK);
  tft.drawString(String((int)chamberTemp) + "C", chamberX, chamberY + 18);
  tft.unloadFont();
}

// ============================================================
//  EXHAUST / RECIRC FANS (right of the picture, hidden at 0%)
// ============================================================
void drawFans() {
  if (!hasPurifier && !hasQidiExhaust) return;
  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.setTextDatum(MC_DATUM);
  drawFan("EXH", exhaustFan, exhaustY);
  drawFan(hasQidiExhaust ? "AUX" : "RECRC", recircFan, recircY);
  tft.unloadFont();
}

void drawFan(const char *label, uint8_t percent, int16_t y) {
  if (percent == 0) {
    tft.fillRect(177, y - 9, 62, 36, TFT_BLACK);
    return;
  }
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(label, fanX, y);
  tft.fillRect(177, y + 9, 62, 18, TFT_BLACK);  // clear number line only
  tft.drawString(String(percent) + "%", fanX, y + 18);
}

// ============================================================
//  PHASE 3 — UPDATE DISPLAY
// ============================================================
void updatePrinterDisplay(PrinterState state) {
  tft.setTextDatum(MC_DATUM);

  // Always update temperature gauges
  if (round(nozzleTemp) != lastNozzleTemp) {
    lastNozzleTemp = round(nozzleTemp);
    handleGauge(nozzleGauge, lastNozzleTemp);
  }
  if (round(bedTemp) != lastBedTemp) {
    lastBedTemp = round(bedTemp);
    handleGauge(bedGauge, lastBedTemp);
  }

  switch (state) {

    case STATE_IDLE:
      tft.drawSmoothArc(120, gaugeY, 32, 22, 40, 320, TFT_DARKGREY, TFT_BLACK, false);
      tft.fillCircle(120, gaugeY, 20, TFT_BLACK);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(strIdle, 120, dataY, 2);

      if (lastState == STATE_PRINTING || lastState == STATE_PREP || lastState == STATE_FAILED) {  // clear old filename, redraw idle
        thePrintFile = "";
        thePrintFileRaw = "";
        showIdle = false;
        if (!justFinished) tft.fillRect(0, filenameY - 14, 239, 16, TFT_BLACK);  // clear filename line
      }

      if (!showIdle && !justFinished) {
        tft.fillRect(0, statusZoneY, 239, statusZoneH, TFT_BLACK);
        if (maintDue && LittleFS.exists(MAINT_IMAGE)) drawBmpCentred(MAINT_IMAGE);
        else {
          drawBmp(LittleFS, IDLE_IMAGE, graphicX + 7, graphicY + 7);
          if (maintDue) {  // no picture for it: say so under the idle one
            tft.loadFont(AA_FONT_SMALL, LittleFS);
            tft.setTextDatum(BC_DATUM);
            tft.setTextColor(TFT_ORANGE, TFT_BLACK);
            tft.drawString(strMaintDue, 120, endTimeY);
            tft.unloadFont();
          }
        }
        showIdle = true;
      }
      drawChamber();
      drawFans();
      activeETA = false;
      break;

    case STATE_PREP:
      tft.drawSmoothArc(120, gaugeY, 32, 22, 40, 320, TFT_DARKGREY, TFT_BLACK, false);
      tft.fillCircle(120, gaugeY, 20, TFT_BLACK);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(strPrep, 120, dataY, 2);
      if (!showIdle || lastState != STATE_PREP) {  // replace idle/done picture
        tft.fillRect(0, statusZoneY, 239, statusZoneH, TFT_BLACK);
        drawBmp(LittleFS, HEATING_IMAGE, graphicX, graphicY);
        showIdle = true;
        justFinished = false;
      }
      drawChamber();
      drawFans();
      activeETA = false;
      break;

    case STATE_PRINTING:
      showIdle = false;
      justFinished = false;
      // Serial.println("STATE_PRINTING - lastState: " + String(lastState) + " thePrintFile: " + thePrintFile);
      if (thePrintFile != "" && lastState != STATE_PRINTING) {
        // Serial.println("Thumbnail block firing - lastState: " + String(lastState));
        // Serial.println("thePrintFile on reconnect: " + thePrintFile);
        ntfyResetForNewPrint();
        tft.fillRect(0, statusZoneY, 239, statusZoneH, TFT_BLACK);
        free(thumbKeep);  // last print's thumbnail
        thumbKeep = nullptr;
        requestThumbnail(thePrintFileRaw);  // netTask fetches it
        tft.loadFont(AA_FONT_SMALL, LittleFS);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setTextDatum(BC_DATUM);
        tft.fillRect(0, filenameY - 14, 239, 16, TFT_BLACK);  // clear filename line
        drawFileName();  // centred, or cut to fit
        tft.unloadFont();
        handleGauge(progressGauge, 0);  // ← start at 0% immediately
        lastProgress = 0;               // ← force redraw on first real progress
        redrawETA = true;               // new print, new ETA
      }

      progressPercent = uint16_t(progress * 100.0);
      if (progressPercent != lastProgress) {
        lastProgress = progressPercent;
        handleGauge(progressGauge, lastProgress);
      }
      handleThumbLayers(false);  // fill printed layers
     ntfyCheckStall(progress, toolheadX, toolheadY, toolheadZ, toolheadE);  // was progressPercent

      drawChamber();
      drawFans();
      break;

    case STATE_COMPLETE:
      statsDueAt = millis() | 1;  // save the new totals
      lastProgress = 0;
      handleGauge(progressGauge, 0);

      if (thePrintFile != "") {
        ntfyPrintComplete(thePrintFileRaw, savedTotalDuration);  // send notification
        tft.fillRect(0, filenameY - 14, 239, 16, TFT_BLACK);
        handleTimeUsed();
      }
      thePrintFile = "";
      showIdle = true;
      activeETA = false;
      break;

    case STATE_FAILED:
      if (lastState != STATE_FAILED) statsDueAt = millis() | 1;  // save the new totals
      lastProgress = 0;
      handleGauge(progressGauge, 0);

      if (thePrintFile != "") {
        tft.fillRect(0, filenameY - 14, 239, 16, TFT_BLACK);
        finishedCancelled = (printState != "error");  // canceled or cancelled
        handlePrintFailed();
      }
      thePrintFile = "";
      showIdle = true;
      activeETA = false;
      break;
  }
}

// ============================================================
//  handlePrinterStatus
// ============================================================
void handlePrinterStatus() {
  currentState = determinePrinterState();
  ntfyCheckPause(printState == "paused");
  updatePrinterDisplay(currentState);
  handleETA();
}

// ============================================================
//  STATS SCREEN (tap to show, tap or 20 seconds to go back)
// ============================================================
void handleTouch() {
  if (statsOn && statsShown && millis() - statsAt >= STATS_MS) {
    closeStats();
    return;
  }
  if (statsOn && statsDone) drawStatsValues();
  if (statsOn && !statsShown) drawStatsBar();
  if (!(touchscreen.tirqTouched() && touchscreen.touched())) return;
  uint32_t lastTouched = millis();
  while (millis() - lastTouched < 60) {  // wait for release
    if (touchscreen.touched()) lastTouched = millis();
    delay(10);
  }
  if (statsOn) closeStats();
  else openStats();
}

void openStats() {
  const char *labels[STATS_ROWS] = { strJobs, strCompleted, strCancelled, strPrintTime, strFilament, strLongest };
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  statsDone = false;
  bool saved = stats.ok;
  String name = String(netName) + ".local";
  xSemaphoreGive(dataMutex);
  statsOn = true;
  statsShown = false;
  statsPct = statsBarPct = 255;

  tft.fillRect(0, belowClockY, 239, SCREEN_H - belowClockY, TFT_BLACK);
  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  drawFitted(name, statsNameY);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  drawFitted("IP: " + WiFi.localIP().toString(), statsIpY);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  drawFitted(strStats, statsHeadY);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(BR_DATUM);  // labels right-justified on their colons
  int16_t labelW = 0;
  for (uint8_t i = 0; i < STATS_ROWS; i++) labelW = max(labelW, (int16_t)tft.textWidth(String(labels[i]) + ":"));
  for (uint8_t i = 0; i < STATS_ROWS; i++) tft.drawString(String(labels[i]) + ":", statsLeftX + labelW, statsRowY + i * statsRowH);
  statsValueX = statsLeftX + labelW + 10;  // values start past the longest label
  if (!saved) {
    tft.setTextDatum(BL_DATUM);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    for (uint8_t i = 0; i < STATS_ROWS; i++) tft.drawString("...", statsValueX, statsRowY + i * statsRowH);  // still counting
  }
  tft.unloadFont();
  if (saved) drawStatsValues();  // as of the last print, no wait
  else xTaskNotify(netTaskHandle, NET_STATS, eSetBits);  // none yet: netTask fetches them
}

void drawStatsValues() {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  PrintStats s = stats;
  statsDone = false;
  xSemaphoreGive(dataMutex);

  String v[STATS_ROWS];
  if (s.ok) {
    v[0] = String(s.jobs);
    v[1] = s.countsOk ? String(s.done) : "--";
    v[2] = s.countsOk ? String(s.cancelled) : "--";
    v[3] = fmtDuration(s.printTime);
    v[4] = String(s.filament / 1000.0, 2) + " m";  // metres, like Fluidd
    v[5] = fmtDuration(s.longest);
  } else {
    for (uint8_t i = 0; i < STATS_ROWS; i++) v[i] = "--";  // printer off or no history
  }
  tft.fillRect(statsValueX, statsRowY - statsRowH, SCREEN_W - statsValueX, STATS_ROWS * statsRowH, TFT_BLACK);  // clear the dots
  tft.fillRect(statsBarX, statsBarY, statsBarW, statsBarH, TFT_BLACK);  // and the bar
  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.setTextDatum(BL_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  for (uint8_t i = 0; i < STATS_ROWS; i++) tft.drawString(v[i], statsValueX, statsRowY + i * statsRowH);
  tft.unloadFont();
  statsShown = true;
  statsAt = millis();  // 20 s from now
}

void drawStatsBar() {
  uint8_t pct = statsPct;
  if (pct > 100 || pct == statsBarPct) return;
  if (statsBarPct > 100) tft.drawRect(statsBarX, statsBarY, statsBarW, statsBarH, TFT_DARKGREY);
  statsBarPct = pct;
  tft.fillRect(statsBarX + 2, statsBarY + 2, (statsBarW - 4) * pct / 100, statsBarH - 4, TFT_GREEN);
}

String fmtDuration(float secs) {  // Xh Ym like Fluidd, no days
  uint32_t t = secs;
  unsigned h = t / 3600, m = (t % 3600) / 60;
  char buf[24];
  if (h) snprintf(buf, sizeof(buf), "%uh %um", h, m);
  else snprintf(buf, sizeof(buf), "%um", m);
  return buf;
}

void closeStats() {
  statsOn = false;
  restoreScreen();
  xTaskNotify(netTaskHandle, NET_POLL_NOW, eSetBits);  // fresh poll fills in the rest
}

void restoreScreen() {  // redraw what the stats covered
  tft.fillRect(0, belowClockY, 239, SCREEN_H - belowClockY, TFT_BLACK);
  saverOn = false;
  if (printerName == "") {
    showSleep = false;
    handlePrinterOffLine();  // offline picture, screen saver starts its wait again
    return;
  }
  handlePrinterOffLine();  // name, headings, version
  lastNozzleTemp = round(nozzleTemp);
  handleGauge(nozzleGauge, lastNozzleTemp);
  lastBedTemp = round(bedTemp);
  handleGauge(bedGauge, lastBedTemp);

  if (currentState == STATE_PRINTING) {
    handleGauge(progressGauge, progressPercent);
    tft.loadFont(AA_FONT_SMALL, LittleFS);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    drawFileName();
    tft.unloadFont();
    if (thumbKeep) handleThumbLayers(true);  // redraw the kept one
    else if (!thumbDone && thePrintFileRaw != "") requestThumbnail(thePrintFileRaw);  // unless one came in during stats
    redrawETA = true;
  } else if (currentState == STATE_PREP) {
    showIdle = false;  // heating picture on the next poll
  } else if (justFinished) {
    if (finishedOK) handleTimeUsed();
    else handlePrintFailed();
    handleGauge(progressGauge, 0);
  } else {
    showIdle = false;  // idle picture on the next poll
  }
}

// netTask: job totals from Moonraker history, saved for when the printer's off
void serviceStats(const String &base, bool online) {
  PrintStats s = {};
  if (online) s.ok = fetchStats(base, s);
  if (s.ok) s.countsOk = fetchJobCounts(base, s);
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  PrintStats old = stats;
  if (s.ok && !s.countsOk && old.ok && old.countsOk) {  // count failed: keep the last one
    s.countsOk = true;
    s.done = old.done;
    s.cancelled = old.cancelled;
  }
  if (s.ok) stats = s;  // failed: keep the saved ones
  statsDone = true;
  xSemaphoreGive(dataMutex);
  if (s.ok && (!old.ok || s.countsOk != old.countsOk || s.jobs != old.jobs || s.done != old.done || s.cancelled != old.cancelled
               || s.printTime != old.printTime || s.filament != old.filament || s.longest != old.longest)) {
    Preferences p;
    p.begin("stats", false);
    p.putBytes("last", &s, sizeof(s));
    p.end();
  }
}

void loadStats() {
  Preferences p;
  if (!p.begin("stats", true)) return;  // never saved
  if (p.getBytesLength("last") == sizeof(stats)) p.getBytes("last", &stats, sizeof(stats));
  p.end();
}

void forgetStats() {  // other printer: saved totals aren't its
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  stats.ok = false;
  xSemaphoreGive(dataMutex);
  Preferences p;
  p.begin("stats", false);
  p.remove("last");
  p.end();
}

bool fetchStats(const String &base, PrintStats &s) {
  HTTPClient http;
  beginHTTP(http, base + "/server/history/totals");
  if (http.GET() != 200) {
    http.end();
    return false;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, http.getString());
  http.end();
  if (error) return false;
  JsonObject t = doc["result"]["job_totals"];
  s.jobs = (uint32_t)(t["total_jobs"] | 0.0f);
  s.printTime = t["total_print_time"] | 0.0f;
  s.filament = t["total_filament_used"] | 0.0f;
  s.longest = t["longest_print"] | 0.0f;
  return true;
}

struct YieldReader {  // big histories (QIDI) tripped the core 0 watchdog
  Stream &s;
  uint32_t n = 0;
  int32_t size = 0;           // page bytes
  float from = 0, span = 0;   // page's share of the count, %; span 0 = no bar
  void tick() {
    vTaskDelay(1);
    if (span > 0 && size > 0) statsPct = min(99, (int)(from + span * n / size));
  }
  int read() {
    if (++n % 1024 == 0) tick();
    char c;
    return s.readBytes(&c, 1) ? (uint8_t)c : -1;  // waits for data, read() doesn't
  }
  size_t readBytes(char *buf, size_t len) {
    tick();
    size_t r = s.readBytes(buf, len);
    n += r;
    return r;
  }
};

// completed and cancelled, counted from the job list
// oldest first; settled jobs are saved, so only new ones are read next time
#define JOBS_RECHECK 5  // newest jobs read every time, one may still be printing
bool fetchJobCounts(const String &base, PrintStats &s) {
  Preferences p;
  p.begin("jobcounts", false);
  uint32_t n = p.getUInt("n", 0);  // settled jobs and their counts
  uint32_t done = p.getUInt("done", 0);
  uint32_t canc = p.getUInt("canc", 0);
  double lastT = p.getDouble("t", 0);  // start time of the last settled job
  uint32_t savedN = n, n0 = n;
  JsonDocument filter;
  filter["result"]["count"] = true;
  filter["result"]["jobs"][0]["status"] = true;
  filter["result"]["jobs"][0]["start_time"] = true;
  s.done = done;
  s.cancelled = canc;
  uint32_t idx = n ? n - 1 : 0;  // last settled job read again: same history?
  uint32_t total = s.jobs;  // from totals until the list says
  bool ok = true;
  for (uint8_t page = 0; page < 50; page++) {  // 100 jobs a page, 5000 max
    HTTPClient http;
    beginHTTP(http, base + "/server/history/list?order=asc&limit=100&start=" + String(idx));
    http.useHTTP10(true);  // no chunking, so it can be parsed as it arrives
    if (http.GET() != 200) {
      http.end();
      ok = false;
      break;
    }
    JsonDocument doc;
    YieldReader rd{ http.getStream() };
    uint32_t todo = (total > n0) ? total - n0 : 0;
    if (todo > 100) {  // more than a page: show the bar
      rd.size = http.getSize();
      rd.from = (idx > n0) ? 100.0f * (idx - n0) / todo : 0;
      rd.span = 100.0f * 100 / todo;
    }
    DeserializationError error = deserializeJson(doc, rd, DeserializationOption::Filter(filter));
    http.end();
    if (error) {
      ok = false;
      break;
    }
    total = doc["result"]["count"] | 0;
    JsonArray jobs = doc["result"]["jobs"];
    if (page == 0 && n && (n > total || jobs[0]["start_time"].as<double>() != lastT)) {  // other printer or jobs deleted
      n = n0 = done = canc = 0;
      lastT = 0;
      savedN = UINT32_MAX;  // write the fresh count over the old one
      s.done = s.cancelled = 0;
      idx = 0;
      continue;
    }
    for (JsonObject j : jobs) {
      if (idx < n) {  // the check job, already counted
        idx++;
        continue;
      }
      const char *st = j["status"] | "";
      uint8_t c = !strcmp(st, "completed"), x = !strcmp(st, "cancelled");
      s.done += c;
      s.cancelled += x;
      if (idx + JOBS_RECHECK < total) {  // settled
        n = idx + 1;
        done += c;
        canc += x;
        lastT = j["start_time"] | 0.0;
      }
      idx++;
    }
    if (jobs.size() < 100) break;  // last page
  }
  if (n != savedN) {  // only write when there's more to keep
    p.putUInt("n", n);
    p.putUInt("done", done);
    p.putUInt("canc", canc);
    p.putDouble("t", lastT);
  }
  p.end();
  return ok;
}

// ============================================================
//  MAINTENANCE (print hours or months since the last service)
// ============================================================
void maintUpdate() {
  if (!maintHours && !maintMonths) {
    setMaintDue(false);
    return;
  }
  if (!maintDate) {  // just turned on: count from now
    if (utc < 1700000000) return;  // no clock yet
    maintDate = utc;
    maintBase = -1;
    saveMaint();
  }
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  bool ok = stats.ok;
  float t = stats.printTime;
  xSemaphoreGive(dataMutex);
  if (ok && (maintBase < 0 || t < maintBase)) {  // first totals, or history cleared / other printer
    maintBase = t;
    saveMaint();
  }
  bool due = maintHours && ok && t - maintBase >= maintHours * 3600.0f;
  if (maintMonths && utc >= maintDueDate()) due = true;
  setMaintDue(due);
}

time_t maintDueDate() {  // last service plus maintMonths
  tmElements_t tm;
  breakTime(maintDate, tm);
  uint16_t m = tm.Month - 1 + maintMonths;
  tm.Year += m / 12;
  tm.Month = m % 12 + 1;
  return makeTime(tm);
}

void setMaintDue(bool due) {
  if (due == maintDue) return;
  maintDue = due;
  if (!justFinished) showIdle = false;  // swap the idle picture
  if (due && !maintSent) {
    ntfySend("Time for printer maintenance", "Maintenance Due", "default");
    maintSent = true;
    saveMaint();
  }
}

void handleMaintDone() {  // web page button: count again from now
  maintDate = utc;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  maintBase = stats.ok ? stats.printTime : -1;
  xSemaphoreGive(dataMutex);
  maintSent = false;
  saveMaint();
  maintUpdate();
  server.sendHeader("Location", "/");
  server.send(303);
}

String maintStatus() {  // "Last done: 2026-12-15 · Printed since: 12h"
  String d = "--";
  if (maintDate) {
    time_t l = toLocal(maintDate);
    char buf[12];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year(l), month(l), day(l));
    d = buf;
  }
  String s = String(wcMaintLast) + ": " + d;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  bool ok = stats.ok;
  float t = stats.printTime;
  xSemaphoreGive(dataMutex);
  if (maintDate && ok && maintBase >= 0) s += " &middot; " + String(wcMaintSince) + ": " + String((uint32_t)((t - maintBase) / 3600)) + "h";
  if (maintDue) s += " &middot; <span style='color:#ff9800'>" + String(wcMaintDueNow) + "</span>";
  return s;
}

// ============================================================
//  WIFI CONFIG AP SCREEN
// ============================================================
void configModeCallback(WiFiManager *myWiFiManager) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString(String(hostNameCYD), SCREEN_W / 2, SCREEN_H / 2, 4);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.loadFont(AA_FONT_SMALL, LittleFS);
  tft.drawString(strAPActive, SCREEN_W / 2, (SCREEN_H / 2) + 36, 2);
  tft.unloadFont();
  delay(2000);
}

// ============================================================
//  nfty setup
// ============================================================

String ntfyServerDisplay() {
  String s = ntfyServer;
  s.replace("https://", "");
  s.replace("http://", "");
  // Strip port if present
  int colonIdx = s.lastIndexOf(':');
  if (colonIdx > 0) s = s.substring(0, colonIdx);
  return s;
}

// ============================================================
//  WEB PAGE — dark theme
// ============================================================
String SendHTML(String savedPopup) {
  String page = String(HTML_TEMPLATE);

  // Header
  // Printer name up top, KlippyMon small below; just KlippyMon if no name yet
  String title = printerName;
  if (title == "") {
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    title = netName;  // last Fluidd name while the printer is off
    xSemaphoreGive(dataMutex);
  }
  title.replace("&", "&amp;");
  title.replace("<", "&lt;");
  bool named = !title.equalsIgnoreCase(hostNameCYD);
  page.replace("%TITLE_NAME%", title);
  page.replace("%APP_NAME%", named ? "<div class=\"app\">KlippyMon</div>" : "");
  page.replace("%VERSION%", String(VERSION));
  page.replace("%WIFI_QUALITY%", String(getWifiQuality()));

  page.replace("%SAVED_POPUP%", savedPopup);// empty unless just saved

  // WiFi reset modal
  page.replace("%WIFI_RESET_TITLE%", String(wcWifiResetTitle));
  page.replace("%WIFI_RESET_BODY%", String(wcWifiResetBody));
  page.replace("%WIFI_RESET_YES%", String(wcWifiResetYes));
  page.replace("%WIFI_RESET_CANCEL%", String(wcWifiResetCancel));
  page.replace("%WIFI_RESET_BTN%", String(wcWifiResetBtn));

  // Section headings
  page.replace("%SEC_PRINTER%", String(wcSecPrinter));
  page.replace("%SEC_NTFY%", String(wcSecNtfy));
  page.replace("%SEC_WIFI%", String(wcSecWifi));

  // Printer setup block
  page.replace("%PRINTER_SETUP%", getPrinterSetup());

  // Ntfy labels
  page.replace("%NTFY_ENABLED%", String(wcNtfyEnabled));
  page.replace("%NTFY_SERVER%", String(wcNtfyServer));
  page.replace("%NTFY_PORT%", String(wcNtfyPort));
  page.replace("%NTFY_TOPIC%", String(wcNtfyTopic));
  page.replace("%NTFY_TOKEN%", String(wcNtfyToken));
  page.replace("%NTFY_STALL_MIN%", String(wcNtfyStallMin));

  // Ntfy values
  page.replace("%NTFY_ENABLED_CHECKED%", ntfyEnabled ? " checked" : "");
  page.replace("%NTFY_SERVER_VAL%", ntfyServerDisplay());
  page.replace("%NTFY_PORT_VAL%", ntfyPort);
  page.replace("%NTFY_TOPIC_VAL%", ntfyTopic);
  page.replace("%NTFY_TOKEN_VAL%", ntfyToken);
  page.replace("%NTFY_STALL_MIN_VAL%", String(ntfyStallMin));

  // Maintenance
  page.replace("%SEC_MAINT%", String(wcSecMaint));
  page.replace("%MAINT_HOURS%", String(wcMaintHours));
  page.replace("%MAINT_MONTHS%", String(wcMaintMonths));
  page.replace("%MAINT_OFF%", String(wcMaintOff));
  page.replace("%MAINT_HOURS_VAL%", String(maintHours));
  page.replace("%MAINT_MONTHS_VAL%", String(maintMonths));
  page.replace("%MAINT_STATUS%", maintStatus());
  page.replace("%MAINT_DONE_BTN%", String(wcMaintDoneBtn));
  page.replace("%MAINT_DONE_TITLE%", String(wcMaintDoneTitle));
  page.replace("%MAINT_DONE_BODY%", String(wcMaintDoneBody));
  page.replace("%MAINT_DONE_YES%", String(wcMaintDoneYes));

  // Save button
  page.replace("%SAVE_BTN%", String(wcSaveBtn));

  return page;
}

void handlePrinterUpdate() {
  String oldIP = printerIP;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  if (server.hasArg("printerIP")) printerIP = server.arg("printerIP");
  if (server.hasArg("printerPort")) printerPort = server.arg("printerPort");
  xSemaphoreGive(dataMutex);
  if (printerIP != oldIP) forgetStats();  // fetched again when it's found
  show24HR = server.hasArg("show24HR");
  invertColours = server.hasArg("invertColours");
  tzOverride = server.hasArg("tzOverride");
  if (server.hasArg("tzOverrideOffset")) tzOverrideOffset = server.arg("tzOverrideOffset").toInt();
  if (server.hasArg("thumbColour")) thumbColour = server.arg("thumbColour").toInt();
  thumbLayers = server.hasArg("thumbLayers");
  ntfyEnabled = server.hasArg("ntfyEnabled");
  if (server.hasArg("ntfyServer")) {
    ntfyServer = server.arg("ntfyServer");
    ntfyServer.trim();
  }
  if (server.hasArg("ntfyPort")) {
    ntfyPort = server.arg("ntfyPort");
    ntfyPort.trim();
  }
  if (server.hasArg("ntfyTopic")) {
    ntfyTopic = server.arg("ntfyTopic");
    ntfyTopic.trim();
  }
  if (server.hasArg("ntfyToken")) {
    ntfyToken = server.arg("ntfyToken");
    ntfyToken.trim();
  }
  if (server.hasArg("ntfyStallMin")) ntfyStallMin = server.arg("ntfyStallMin").toInt();
  uint16_t mh = server.hasArg("maintHours") ? constrain(server.arg("maintHours").toInt(), 0, 65535) : maintHours;
  uint8_t mm = server.hasArg("maintMonths") ? constrain(server.arg("maintMonths").toInt(), 0, 255) : maintMonths;
  if (mh != maintHours || mm != maintMonths) {  // new limits: may need telling again
    maintHours = mh;
    maintMonths = mm;
    maintSent = false;
    saveMaint();
  }

  // Build the full ntfy URL
  if (!ntfyServer.startsWith("http://") && !ntfyServer.startsWith("https://")) {
    bool isIP = true;
    for (char c : ntfyServer) {
      if (!isDigit(c) && c != '.') {
        isIP = false;
        break;
      }
    }
    ntfyServer = isIP ? "http://" + ntfyServer + ":" + ntfyPort
                      : "https://" + ntfyServer;
  }

  writeSettings();  // ← everything is set before we save

  // Reset display
  tft.invertDisplay(invertColours);
  tft.fillRect(0, clockBottomY, 239, SCREEN_H - clockBottomY, TFT_BLACK);
  drawVersionString();
  printerName = "";
  showSleep = false;
  showIdle = false;
  saverOn = false;
  statsOn = false;
  justFinished = false;
  currentState = STATE_IDLE;
  lastState = STATE_IDLE;

  xSemaphoreTake(dataMutex, portMAX_DELAY);
  netReset = true;
  lastSeq = sharedData.seq;  // skip any old result
  xSemaphoreGive(dataMutex);
  xTaskNotify(netTaskHandle, NET_POLL_NOW, eSetBits);
  server.sendHeader("Location", "/?saved=1");  // back to the page, popup says it's saved
  server.send(303);
}

// Saved popup: a click anywhere closes it. The ?saved=1 comes off the address, so a refresh doesn't show it again.
String buildSavedPopup() {
  return "<div class='mbg open' onclick='this.classList.remove(\"open\")'>"
         "<div class='modal okm'><h3>" + String(wcSaved) + "</h3>"
         "<div class='mbtns'><button type='button' class='mok okb'>" + String(wcOkBtn) + "</button></div>"
         "</div></div>"
         "<script>history.replaceState(null,'','/');</script>";
}

// Every UTC offset in use, in minutes, for the override dropdown
static const int16_t TZ_CHOICES[] = {
  -720, -660, -600, -570, -540, -480, -420, -360, -300, -240, -210, -180, -150, -120, -60,
  0, 60, 120, 180, 210, 240, 270, 300, 330, 345, 360, 390, 420, 480, 525, 540, 570,
  600, 630, 660, 720, 765, 780, 825, 840
};
static const uint8_t TZ_CHOICE_COUNT = sizeof(TZ_CHOICES) / sizeof(TZ_CHOICES[0]);

// "UTC−8" or "UTC+5:30"; full always shows the minutes ("UTC−8:00")
String utcLabel(int32_t secs, bool full) {
  int32_t mins = abs(secs) / 60;
  String s = String("UTC") + (secs < 0 ? "&minus;" : "+") + String(mins / 60);
  if (full || mins % 60) s += (mins % 60 < 10 ? ":0" : ":") + String(mins % 60);
  return s;
}

// Override toggle + offset list, the service's offset below
// Box off: the list starts at the received offset, so it's one step up or down to fix
String tzOverrideField() {
  int32_t shown = tzOverride ? tzOverrideOffset : tzOffset;
  String html = "<div><div class='tzbox'><label class='toggle'><input type='checkbox' name='tzOverride'"
                + String(tzOverride ? " checked" : "") + "><span class='slider'></span></label>"
                "<select name='tzOverrideOffset'>";
  for (uint8_t i = 0; i < TZ_CHOICE_COUNT; i++) {
    int32_t secs = TZ_CHOICES[i] * 60;
    html += "<option value='" + String(secs) + "'" + (secs == shown ? " selected" : "") + ">"
            + utcLabel(secs, true) + "</option>";
  }
  html += "</select></div><div class='tzrecv'>" + String(wcTzReceived) + ": " + utcLabel(tzOffset, false) + "</div></div>";
  return html;
}

String getPrinterSetup() {
  String printerForm = String(printer_Info);
  printerForm.replace("%LBL_PRINTER_IP%", String(wcPrinterIP));
  printerForm.replace("%LBL_PRINTER_PORT%", String(wcPrinterPort));
  printerForm.replace("%LBL_CLOCK24%", String(wcClock24));
  printerForm.replace("%IP%", printerIP);
  printerForm.replace("%PORT%", printerPort);
  printerForm.replace("%boxState%", show24HR ? "checked" : "unchecked");
  printerForm.replace("%LBL_INVERT%", String(wcInvert));
  printerForm.replace("%LBL_INVERT_HINT%", String(wcInvertHint));
  printerForm.replace("%invertState%", invertColours ? "checked" : "");
  printerForm.replace("%LBL_TZ_OVERRIDE%", String(wcTzOverride));
  printerForm.replace("%TZ_OVERRIDE%", tzOverrideField());
  printerForm.replace("%LBL_THUMB_COLOUR%", String(wcThumbColour));
  String sw = "<div class='swatches'>";
  for (uint8_t i = 0; i < THUMB_COLOURS; i++) {
    char bg[8];
    snprintf(bg, sizeof(bg), "#%02x%02x%02x", THUMB_RGB[i][0], THUMB_RGB[i][1], THUMB_RGB[i][2]);
    sw += "<label class='sw'><input type='radio' name='thumbColour' value='" + String(i) + "'" + (i == thumbColour ? " checked" : "")
          + "><span style='background:" + (i == 0 ? String("linear-gradient(135deg,#e53935,#fdd835,#43a047,#1e88e5,#8e24aa)") : String(bg)) + "'></span></label>";
  }
  printerForm.replace("%THUMB_COLOUR%", sw + "</div>");  // first square = slicer's colours
  printerForm.replace("%LBL_THUMB_LAYERS%", String(wcThumbLayers));
  printerForm.replace("%LBL_THUMB_LAYERS_HINT%", String(wcThumbLayersHint));
  printerForm.replace("%thumbLayersState%", thumbLayers ? "checked" : "");
  return printerForm;
}

void writeSettings() {  // NVS survives sketch and LittleFS uploads
  prefs.begin("klippymon", false);
  prefs.putString("printerIP", printerIP);
  prefs.putString("printerPort", printerPort);
  prefs.putBool("show24HR", show24HR);
  prefs.putBool("invertColours", invertColours);
  prefs.putString("ntfyPort", ntfyPort);
  prefs.putBool("ntfyEnabled", ntfyEnabled);
  prefs.putString("ntfyServer", ntfyServer);
  prefs.putString("ntfyTopic", ntfyTopic);
  prefs.putString("ntfyToken", ntfyToken);
  prefs.putUChar("ntfyStallMin", ntfyStallMin);
  prefs.putInt("tzOffset", tzOffset);
  prefs.putBool("tzOverride", tzOverride);
  prefs.putInt("tzOvrOffset", tzOverrideOffset);  // NVS keys max 15 chars
  prefs.putUChar("thumbColour", thumbColour);
  prefs.putBool("thumbLayers", thumbLayers);
  prefs.putUShort("maintHours", maintHours);
  prefs.putUChar("maintMonths", maintMonths);
  prefs.end();
}

void saveMaint() {  // last service, kept apart from the settings
  prefs.begin("klippymon", false);
  prefs.putULong("maintDate", maintDate);
  prefs.putFloat("maintBase", maintBase);
  prefs.putBool("maintSent", maintSent);
  prefs.end();
}

void readSettings() {
  prefs.begin("klippymon", true);
  bool saved = prefs.isKey("printerIP");
  if (saved) {
    printerIP = prefs.getString("printerIP", printerIP);
    printerPort = prefs.getString("printerPort", printerPort);
    show24HR = prefs.getBool("show24HR", show24HR);
    invertColours = prefs.getBool("invertColours", invertColours);
    ntfyPort = prefs.getString("ntfyPort", ntfyPort);
    ntfyEnabled = prefs.getBool("ntfyEnabled", ntfyEnabled);
    ntfyServer = prefs.getString("ntfyServer", ntfyServer);
    ntfyTopic = prefs.getString("ntfyTopic", ntfyTopic);
    ntfyToken = prefs.getString("ntfyToken", ntfyToken);
    ntfyStallMin = prefs.getUChar("ntfyStallMin", ntfyStallMin);
    tzOffset = prefs.getInt("tzOffset", tzOffset);
    tzOverride = prefs.getBool("tzOverride", tzOverride);
    tzOverrideOffset = prefs.getInt("tzOvrOffset", tzOverrideOffset);
    thumbColour = prefs.getUChar("thumbColour", thumbColour);
    thumbLayers = prefs.getBool("thumbLayers", thumbLayers);
  }
  maintHours = prefs.getUShort("maintHours", maintHours);
  maintMonths = prefs.getUChar("maintMonths", maintMonths);
  maintDate = prefs.getULong("maintDate", maintDate);
  maintBase = prefs.getFloat("maintBase", maintBase);
  maintSent = prefs.getBool("maintSent", maintSent);
  if (prefs.isKey("netName")) strlcpy(netName, prefs.getString("netName").c_str(), sizeof(netName));
  prefs.end();
  if (!saved) {  // first boot: bring over the old LittleFS settings, if any
    readSettingsFile();
    writeSettings();
  }
}

void readSettingsFile() {  // pre-4.2 settings in LittleFS
  if (!LittleFS.exists(CONFIG)) return;
  fs::File fr = LittleFS.open(CONFIG, "r");
  String line;
  while (fr.available()) {
    line = fr.readStringUntil('\n');
    if (line.indexOf("printerIP=") >= 0) {
      printerIP = line.substring(10);
      printerIP.trim();
    }
    if (line.indexOf("printerPort=") >= 0) {
      printerPort = line.substring(12);
      printerPort.trim();
    }
    if (line.indexOf("show24HR=") >= 0) show24HR = line.substring(9).toInt();
    if (line.startsWith("invertColours=")) invertColours = line.substring(14).toInt();
    if (line.indexOf("ntfyPort=") >= 0) {
      ntfyPort = line.substring(9);
      ntfyPort.trim();
    };  // read custom port local host
    if (line.indexOf("ntfyEnabled=") >= 0) ntfyEnabled = line.substring(12).toInt();
    if (line.indexOf("ntfyServer=") >= 0) {
      ntfyServer = line.substring(11);
      ntfyServer.trim();
    }
    if (line.indexOf("ntfyTopic=") >= 0) {
      ntfyTopic = line.substring(10);
      ntfyTopic.trim();
    }
    if (line.indexOf("ntfyToken=") >= 0) {
      ntfyToken = line.substring(10);
      ntfyToken.trim();
    }
    if (line.indexOf("ntfyStallMin=") >= 0) ntfyStallMin = line.substring(13).toInt();
    if (line.indexOf("tzOffset=") >= 0) tzOffset = line.substring(9).toInt();
    if (line.startsWith("tzOverride=")) tzOverride = line.substring(11).toInt();
    if (line.startsWith("tzOverrideOffset=")) tzOverrideOffset = line.substring(17).toInt();
  }
  fr.close();
}

String buildQueryURL(const String &base) {
  String url = base + printQuery;
  if (hasPurifier) url += "&purifier";
  if (hasQidiExhaust) url += "&output_pin+fan3&output_pin+fan2";
  if (hasChamber) {
    String encodedName = chamberSensorName;
    encodedName.replace(" ", "+");
    url += "&" + encodedName;
  }
  url += extraExtruders;
  return url;
}

// ============================================================
//  BMP DRAW FROM LittleFS
// ============================================================
void drawBmp(fs::FS &fs, const char *filename, int16_t x, int16_t y) {
  if ((x >= tft.width()) || (y >= tft.height())) return;

  fs::File bmpFS = fs.open(filename, "r");
  if (!bmpFS) {
    Serial.print("BMP not found: ");
    Serial.println(filename);
    return;
  }

  uint32_t seekOffset;
  uint16_t w, h, row;
  uint8_t r, g, b;

  if (read16(bmpFS) == 0x4D42) {
    read32(bmpFS);
    read32(bmpFS);
    seekOffset = read32(bmpFS);
    read32(bmpFS);
    w = read32(bmpFS);
    h = read32(bmpFS);

    if ((read16(bmpFS) == 1) && (read16(bmpFS) == 24) && (read32(bmpFS) == 0)) {
      y += h - 1;
      bool oldSwapBytes = tft.getSwapBytes();
      tft.setSwapBytes(true);
      bmpFS.seek(seekOffset);

      uint16_t padding = (4 - ((w * 3) & 3)) & 3;
      uint8_t lineBuffer[w * 3 + padding];

      for (row = 0; row < h; row++) {
        bmpFS.read(lineBuffer, sizeof(lineBuffer));
        uint8_t *bptr = lineBuffer;
        uint16_t *tptr = (uint16_t *)lineBuffer;
        for (uint16_t col = 0; col < w; col++) {
          b = *bptr++;
          g = *bptr++;
          r = *bptr++;
          *tptr++ = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        }
        tft.pushImage(x, y--, w, 1, (uint16_t *)lineBuffer);
      }
      tft.setSwapBytes(oldSwapBytes);
    } else {
      Serial.println("BMP must be 24-bit uncompressed.");
    }
  }
  bmpFS.close();
}

void drawBmpCentred(const char *filename) {  // any size up to 110 x 110, centred in the graphic box
  fs::File f = LittleFS.open(filename, "r");
  if (!f) return;
  f.seek(18);
  int16_t w = read32(f), h = read32(f);
  f.close();
  drawBmp(LittleFS, filename, graphicX + (110 - w) / 2, graphicY + (110 - h) / 2);
}

uint16_t read16(fs::File &f) {
  uint16_t result;
  ((uint8_t *)&result)[0] = f.read();
  ((uint8_t *)&result)[1] = f.read();
  return result;
}

uint32_t read32(fs::File &f) {
  uint32_t result;
  ((uint8_t *)&result)[0] = f.read();
  ((uint8_t *)&result)[1] = f.read();
  ((uint8_t *)&result)[2] = f.read();
  ((uint8_t *)&result)[3] = f.read();
  return result;
}

// ============================================================
//  FILENAME HELPER
// ============================================================
String extractFileName(const String &path, bool withExt) {
  int slashIdx = path.lastIndexOf('/');
  int start = (slashIdx >= 0) ? slashIdx + 1 : 0;

  String result;
  if (!withExt) {
    int dotIdx = path.lastIndexOf('.');
    int end = (dotIdx > start) ? dotIdx : path.length();
    result = path.substring(start, end);
  } else {
    result = path.substring(start);
  }

  return result;
}

// Filename on its line: centred if it fits, otherwise left justified and cut with "..." so it never wraps.
// Uses the loaded font and the colour already set.
void drawFileName() {
  drawFitted(thePrintFile, filenameY);
}

void drawFitted(String s, int16_t y) {  // centred, or cut with "..." if too wide
  const int16_t maxW = SCREEN_W - 4;
  uint8_t datum = tft.getTextDatum();
  if (tft.textWidth(s) <= maxW) {
    tft.setTextDatum(BC_DATUM);
    tft.drawString(s, SCREEN_W / 2, y);
  } else {
    while (s.length() && tft.textWidth(s + "...") > maxW) {
      while (s.length() && (s[s.length() - 1] & 0xC0) == 0x80) s.remove(s.length() - 1);  // whole UTF-8 characters only
      if (s.length()) s.remove(s.length() - 1);
    }
    tft.setTextDatum(BL_DATUM);
    tft.drawString(s + "...", 2, y);
  }
  tft.setTextDatum(datum);
}

// ============================================================
//  WIFI RESET
// ============================================================
void handleWifiReset() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString(strWifiReset, SCREEN_W / 2, SCREEN_H / 2, 2);
  delay(5000);
  redirectHome();
  delay(1000);
  WiFiManager wifiManager;
  wifiManager.resetSettings();
  ESP.restart();
}

void redirectHome() {
  server.sendHeader("Location", String("/"), true);
  server.sendHeader("Cache-Control", "no-cache, no-store");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "-1");
  server.send(302, "text/plain", "");
  server.client().stop();
}

// Called by PNGdec for each decoded row
#define THUMB_BOX 110        // thumbnail area is 110x110
#define THUMB_MAX_W 512      // widest PNG we'll decode
uint8_t thumbScale = 1;      // keep every Nth pixel/row
int thumbOffX = 0, thumbOffY = 0;
uint16_t thumbLine[THUMB_MAX_W];

uint8_t thumbPass = 0;               // 1 = scan shades and rows, 0 = draw
bool thumbRecolour = false;          // draw in the web page colour
uint8_t thumbLo = 0, thumbHi = 255;  // object's shade range (2nd-90th percentile)
uint16_t thumbHist[256];             // shade counts from pass 1

#define THUMB_DIM_LO 90                    // unprinted layers: grey range 0-255
#define THUMB_DIM_HI 190
int16_t thumbTop = 0, thumbBot = 0;        // object's first and last row
uint8_t thumbRowSolid[THUMB_BOX];          // object pixels in each row
int16_t thumbCut = -1;                     // rows above it are dimmed, -1 = none
int16_t thumbRowLo = 0, thumbRowHi = THUMB_BOX;  // rows to push
#define PANEL_RADIUS 8                     // thumbnail card's corner radius

uint16_t panel565() {
  return ((THUMB_PANEL[0] >> 3) << 11) | ((THUMB_PANEL[1] >> 2) << 5) | (THUMB_PANEL[2] >> 3);
}

uint8_t panelInset(int16_t row) {  // pixels cut off each end of a card row
  int16_t d = min(row, (int16_t)(THUMB_BOX - 1 - row));
  if (d >= PANEL_RADIUS) return 0;
  float dy = PANEL_RADIUS - d - 0.5f;
  return PANEL_RADIUS - (uint8_t)(sqrtf(PANEL_RADIUS * PANEL_RADIUS - dy * dy) + 0.5f);
}

void drawThumbPanel() {  // rounded grey card behind the thumbnail
  uint16_t c = panel565();
  for (int16_t r = 0; r < THUMB_BOX; r++) {
    uint8_t in = panelInset(r);
    tft.drawFastHLine(graphicX + in, graphicY + r, THUMB_BOX - 2 * in, c);
  }
}

uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t a) {  // fg over bg, a 0-255
  if (a == 255) return fg;
  if (a == 0) return bg;
  uint16_t r = ((bg >> 11) * (255 - a) + (fg >> 11) * a) / 255;
  uint16_t g = (((bg >> 5) & 63) * (255 - a) + ((fg >> 5) & 63) * a) / 255;
  uint16_t b = ((bg & 31) * (255 - a) + (fg & 31) * a) / 255;
  return (r << 11) | (g << 5) | b;
}

uint8_t pixelAlpha(PNGDRAW *pDraw, int x) {  // 255 when the PNG has no alpha
  if (pDraw->iBpp != 8) return 255;
  if (pDraw->iPixelType == PNG_PIXEL_TRUECOLOR_ALPHA) return pDraw->pPixels[x * 4 + 3];
  if (pDraw->iPixelType == PNG_PIXEL_GRAY_ALPHA) return pDraw->pPixels[x * 2 + 1];
  if (pDraw->iPixelType == PNG_PIXEL_INDEXED && pDraw->iHasAlpha) return pDraw->pPalette[768 + pDraw->pPixels[x]];
  return 255;
}

uint8_t pixelShade(uint16_t c) {  // brightness 0-255 of a little-endian RGB565 pixel
  return (((c >> 11) << 3) * 77 + (((c >> 5) & 63) << 2) * 150 + ((c & 31) << 3) * 29) >> 8;
}

bool thumbHasBg = false;  // opaque corner = solid background (QIDI)
uint16_t thumbBg = 0;

bool nearColour(uint16_t a, uint16_t b) {  // RGB565, within ~24 per channel
  return abs((a >> 11) - (b >> 11)) <= 3 && abs(((a >> 5) & 63) - ((b >> 5) & 63)) <= 6 && abs((a & 31) - (b & 31)) <= 3;
}

uint16_t boostPixel(uint16_t c) {  // same boost as the BMPs: darks lifted, more colour
  static uint8_t lut[256];
  static bool ready = false;
  if (!ready) {
    for (int v = 0; v < 256; v++) lut[v] = (v < 12) ? 0 : (uint8_t)(255.0f * powf(v / 255.0f, 0.7f) + 0.5f);  // gamma 0.7, black stays black
    ready = true;
  }
  int ch[3] = { lut[(c >> 11) << 3], lut[((c >> 5) & 63) << 2], lut[(c & 31) << 3] };
  int grey = (ch[0] * 77 + ch[1] * 150 + ch[2] * 29) >> 8;
  for (int i = 0; i < 3; i++) {
    int v = grey + (ch[i] - grey) * 3 / 2;  // saturation x1.5
    v = 64 + (v - 64) * 11 / 10;            // contrast x1.1
    ch[i] = constrain(v, 0, 255);
  }
  return ((ch[0] >> 3) << 11) | ((ch[1] >> 2) << 5) | (ch[2] >> 3);
}

int pngDraw(PNGDRAW *pDraw) {
  if (pDraw->y % thumbScale) return 1;  // skipped row
  int y = pDraw->y / thumbScale;
  if (y >= THUMB_BOX || (thumbPass == 0 && (y < thumbRowLo || y >= thumbRowHi))) return 1;  // row unchanged
  int w = pDraw->iWidth / thumbScale;
  if (w > THUMB_BOX) w = THUMB_BOX;
  png.getLineAsRGB565(pDraw, thumbLine, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);
  if (pDraw->y == 0) {
    thumbHasBg = pixelAlpha(pDraw, 0) == 255;
    thumbBg = thumbLine[0];
  }
  const uint8_t *rgb = THUMB_RGB[thumbColour];
  bool dim = y < thumbCut;
  uint8_t solid = 0;
  uint16_t panel = panel565();
  uint8_t inset = panelInset(thumbOffY + y);
  for (int i = 0; i < w; i++) {
    uint16_t c = thumbLine[i * thumbScale];
    uint8_t a = pixelAlpha(pDraw, i * thumbScale);
    if (thumbHasBg && nearColour(c, thumbBg)) a = 0;  // background shows the card
    uint8_t s = pixelShade(c);
    if (thumbPass == 1) {
      if (a >= 128) solid++;
      if (a >= 128 && thumbHist[s] < 65535) thumbHist[s]++;
      continue;
    }
    if (thumbRecolour) {
      uint16_t lvl = (thumbHi > thumbLo) ? 102 + (s < thumbLo ? 0 : s - thumbLo) * 153 / (thumbHi - thumbLo) : 255;  // stretch to 40-100%
      if (lvl > 255) lvl = 255;
      c = ((rgb[0] * lvl / 255) >> 3) << 11 | ((rgb[1] * lvl / 255) >> 2) << 5 | ((rgb[2] * lvl / 255) >> 3);
    } else {
      c = boostPixel(c);  // slicer's colours, brightened for the panel
    }
    if (dim) {  // unprinted layer: grey, lifted above what the CYD crushes
      uint8_t g = THUMB_DIM_LO + pixelShade(c) * (THUMB_DIM_HI - THUMB_DIM_LO) / 255;
      c = ((g >> 3) << 11) | ((g >> 2) << 5) | (g >> 3);
      if (y == thumbCut - 1) c = THUMB_LINE;  // layer printing now
    }
    c = blend565(panel, c, a);  // soft edges onto the card
    int16_t x = thumbOffX + i;
    if (x < inset || x >= THUMB_BOX - inset) c = 0;  // outside the rounded corner
    thumbLine[i] = (c >> 8) | (c << 8);  // big endian for pushImage
  }
  if (thumbPass == 1) {
    thumbRowSolid[y] = solid;
    if (solid) {
      if (thumbTop < 0) thumbTop = y;
      thumbBot = y;
    }
    return 1;
  }
  tft.pushImage(graphicX + thumbOffX, graphicY + thumbOffY + y, w, 1, thumbLine);
  return 1;  // return 1 to continue decoding
}

int16_t layerCut() {  // first full colour row, -1 = no layer fill
  if (!thumbLayers) return -1;
  float done = constrain(progress, 0.0f, 1.0f);  // no layer info (QIDI): progress alone
  if (totalLayers > 0) {
    int16_t lay = constrain(curLayer, 1, totalLayers);
    done = constrain(progress, (lay - 1) / (float)totalLayers, lay / (float)totalLayers);  // progress fills in the layer printing now
  }
  uint32_t total = 0, acc = 0;
  for (int16_t r = thumbTop; r <= thumbBot; r++) total += thumbRowSolid[r];
  uint32_t target = total * done;  // colour the same share of the object's pixels
  for (int16_t r = thumbBot; r >= thumbTop; r--) {
    if (acc >= target) return r + 1;
    acc += thumbRowSolid[r];
  }
  return thumbTop;
}

void handleThumbLayers(bool full) {  // redraw rows a finished layer changed
  if (!thumbKeep) return;
  int16_t cut = layerCut();
  int16_t a = max(thumbCut, (int16_t)0), b = max(cut, (int16_t)0);
  thumbRowLo = full ? 0 : min(a, b) - (a != b && min(a, b) > 0);  // plus the progress line row
  thumbRowHi = full ? THUMB_BOX : max(a, b);
  thumbCut = cut;
  if (thumbRowLo < thumbRowHi && png.openRAM(thumbKeep, thumbKeepLen, pngDraw) == PNG_SUCCESS) {
    thumbPass = 0;
    tft.startWrite();
    if (full) drawThumbPanel();
    png.decode(NULL, 0);
    tft.endWrite();
    png.close();
  }
  thumbRowLo = 0;
  thumbRowHi = THUMB_BOX;
  if (!thumbLayers) {  // turned off: back to full colour, done
    free(thumbKeep);
    thumbKeep = nullptr;
  }
}

// ============================================================
//  THUMBNAIL
// ============================================================
void requestThumbnail(const String &rawPath) {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  thumbRequest = rawPath;
  xSemaphoreGive(dataMutex);
  xTaskNotify(netTaskHandle, NET_THUMB, eSetBits);
}

void handleThumbnail() {
  if (!thumbDone || statsOn) return;  // stats showing: draw it after

  xSemaphoreTake(dataMutex, portMAX_DELAY);
  uint8_t *buf = thumbBuffer;
  int len = thumbBufferSize;
  thumbBuffer = nullptr;
  thumbDone = false;
  xSemaphoreGive(dataMutex);

  if (printerName != "" && currentState == STATE_PRINTING) {
    if (buf && drawThumbnail(buf, len)) {  // PNG decode to screen
      if (thumbLayers) {  // keep it for layer redraws
        free(thumbKeep);
        thumbKeep = buf;
        thumbKeepLen = len;
        buf = nullptr;
      }
    } else {
      drawBmp(LittleFS, PRINTING_IMAGE, graphicX + 7, graphicY + 7);
    }
  }
  free(buf);
}

bool drawThumbnail(uint8_t *buf, int len) {
  int rc = png.openRAM(buf, len, pngDraw);
  if (rc == PNG_SUCCESS && png.getWidth() > THUMB_MAX_W) {
    Serial.println("PNG too wide: " + String(png.getWidth()));
    png.close();
    return false;
  }
  if (rc == PNG_SUCCESS) {
    int w = png.getWidth(), h = png.getHeight();
    thumbScale = (max(w, h) + THUMB_BOX - 1) / THUMB_BOX;  // shrink big ones to fit
    if (thumbScale < 1) thumbScale = 1;
    thumbOffX = (THUMB_BOX - min(w / thumbScale, THUMB_BOX)) / 2;  // centre small ones
    thumbOffY = (THUMB_BOX - min(h / thumbScale, THUMB_BOX)) / 2;
    thumbRecolour = thumbColour > 0 && thumbColour < THUMB_COLOURS;
    thumbCut = -1;
    thumbRowLo = 0;
    thumbRowHi = THUMB_BOX;
    if (thumbRecolour || thumbLayers) {
      memset(thumbHist, 0, sizeof(thumbHist));
      memset(thumbRowSolid, 0, sizeof(thumbRowSolid));
      thumbTop = -1;
      thumbPass = 1;
      png.decode(NULL, 0);  // find the shade range and object rows first
      png.close();
      if (thumbTop < 0) {  // nothing solid, use the whole image
        thumbTop = 0;
        thumbBot = min(h / thumbScale, THUMB_BOX) - 1;
        memset(thumbRowSolid, 1, sizeof(thumbRowSolid));  // every row counts the same
      }
      uint32_t n = 0, acc = 0;
      for (int i = 0; i < 256; i++) n += thumbHist[i];
      thumbLo = 0;
      thumbHi = 255;
      for (int i = 0, lo = 0; i < 256; i++) {  // skip the odd dark speck and bright edge
        acc += thumbHist[i];
        if (!lo && acc > n / 50) { thumbLo = i; lo = 1; }
        if (acc > n * 9 / 10) { thumbHi = i; break; }
      }
      png.openRAM(buf, len, pngDraw);
      thumbCut = layerCut();
    }
    thumbPass = 0;
    tft.startWrite();
    drawThumbPanel();
    rc = png.decode(NULL, 0);
    tft.endWrite();
    png.close();
    thumbPass = 0;
  } else {
    Serial.println("PNG open failed: " + String(rc));
  }
  return (rc == PNG_SUCCESS);
}

void serviceThumbnail(const String &ip, const String &port) {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  String rawPath = thumbRequest;
  thumbRequest = "";
  xSemaphoreGive(dataMutex);
  if (rawPath == "") return;

  int len = 0;
  uint8_t *buf = fetchThumbnail(ip, port, rawPath, len);  // HTTP download into RAM

  xSemaphoreTake(dataMutex, portMAX_DELAY);
  free(thumbBuffer);
  thumbBuffer = buf;
  thumbBufferSize = len;
  thumbDone = true;
  xSemaphoreGive(dataMutex);
}

String encodePath(const String &s) {  // URL-encode, keep slashes
  String e = s;
  e.replace("%", "%25");
  e.replace(" ", "%20");
  e.replace("(", "%28");
  e.replace(")", "%29");
  e.replace("[", "%5B");
  e.replace("]", "%5D");
  e.replace("&", "%26");
  e.replace("+", "%2B");
  e.replace("#", "%23");
  return e;
}

uint8_t *downloadPNG(const String &url, int &len) {
  HTTPClient http;
  beginHTTP(http, url);
  int httpCode = http.GET();
  if (httpCode != 200) {
    Serial.println("Thumb " + String(httpCode) + ": " + url);
    http.end();
    return nullptr;
  }

  len = http.getSize();
  if (len <= 0 || len > (int)ESP.getMaxAllocHeap() - 16384) {  // unknown size or won't fit in RAM
    Serial.println("Thumb: bad size " + String(len) + ", free block " + String(ESP.getMaxAllocHeap()));
    http.end();
    return nullptr;
  }

  uint8_t *buf = (uint8_t *)malloc(len);
  if (!buf) {
    Serial.println("malloc failed!");
    http.end();
    return nullptr;
  }

  WiFiClient *stream = http.getStreamPtr();
  int bytesRead = 0;
  uint32_t lastData = millis();
  while (http.connected() && bytesRead < len && millis() - lastData < HTTP_RESPONSE_TIMEOUT) {
    int avail = stream->available();
    int n = (avail > 0) ? stream->read(buf + bytesRead, min(avail, len - bytesRead)) : 0;
    if (n > 0) {
      bytesRead += n;
      lastData = millis();
    } else {
      delay(1);
    }
  }
  http.end();

  Serial.println("Thumb " + String(bytesRead) + " bytes: " + url);
  len = bytesRead;
  return buf;
}

uint8_t *fetchThumbnail(const String &ip, const String &port, const String &rawPath, int &len) {
  String base = "http://" + ip + ":" + port;
  int slashIdx = rawPath.lastIndexOf('/');
  String dir = (slashIdx >= 0) ? rawPath.substring(0, slashIdx + 1) : "";  // gcode subfolder
  String thumbFile = (slashIdx >= 0) ? rawPath.substring(slashIdx + 1) : rawPath;
  int dotIdx = thumbFile.lastIndexOf('.');
  if (dotIdx > 0) thumbFile = thumbFile.substring(0, dotIdx);

  // Ask Moonraker which thumbnails this file has (sizes vary by slicer)
  const int MAX_T = 6;
  String urls[MAX_T + 2];
  int keys[MAX_T];
  int count = 0;
  HTTPClient http;
  beginHTTP(http, base + "/server/files/metadata?filename=" + encodePath(rawPath));
  if (http.GET() == 200) {
    JsonDocument filter;
    filter["result"]["thumbnails"][0]["width"] = true;
    filter["result"]["thumbnails"][0]["relative_path"] = true;
    JsonDocument doc;
    if (!deserializeJson(doc, http.getString(), DeserializationOption::Filter(filter))) {
      for (JsonObject t : doc["result"]["thumbnails"].as<JsonArray>()) {
        int w = t["width"] | 0;
        String rel = t["relative_path"] | "";
        if (w <= 0 || w > THUMB_MAX_W || !rel.endsWith(".png") || count >= MAX_T) continue;
        int key = (w >= 96) ? w : 10000 - w;  // smallest that fills the box, else biggest
        int i = count++;
        while (i > 0 && keys[i - 1] > key) {  // insertion sort
          keys[i] = keys[i - 1];
          urls[i] = urls[i - 1];
          i--;
        }
        keys[i] = key;
        urls[i] = base + "/server/files/gcodes/" + encodePath(dir + rel);
      }
    }
  }
  http.end();

  String encodedFile = encodePath(thumbFile);
  urls[count++] = base + "/server/files/gcodes/.thumbs/" + encodedFile + "-110x110.png";  // old default
  urls[count++] = "http://" + ip + "/downloads/humbnail/" + encodedFile + ".png";         // Creality K1 (Nginx, port 80)

  for (int i = 0; i < count; i++) {
    uint8_t *buf = downloadPNG(urls[i], len);
    if (buf) return buf;
    delay(150);  // let the socket close before the next try
  }
  return nullptr;
}
