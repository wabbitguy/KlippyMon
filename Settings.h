/* ESP32 Dev Module 
   NO OTA 2MB APP/2MB SPIFFS
*/

// ── Language ───────────────────────────────────────────────
// Uncomment ONE language only.
#ifndef LANG_FROM_BUILD
#define LANG_EN   // English  (default)
//#define LANG_FR   // French
//#define LANG_DE   // German
//#define LANG_ES   // Spanish
//#define LANG_NL   // Dutch
//#define LANG_PT   // Portuguese
//#define LANG_TR   // Turkish
//#define LANG_IT   // Italian
#endif

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFiManager.h>
#include <time.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <FS.h>
#include "LittleFS.h"
#include <WebServer.h>
#include <Preferences.h>
#include <PNGdec.h>

// Timezone offset
int32_t tzOffset = -25200; // refreshes @2am
bool    tzOverride = false;        // web page override box
int32_t tzOverrideOffset = -25200; // used when tzOverride is on

// IP information of your printer on the LAN
String printerIP = "192.168.1.6";  // default IP, set yours via the web page
String printerPort = "7125";       // Moonraker default. QIDI printers use 10088

// ── ntfy Push Notifications ────────────────────────────────
bool    ntfyEnabled  = false;
String  ntfyServer   = "http://192.168.1.82:2586";// local hosted or https://ntfy.sh
String  ntfyTopic    = "klippymon";
String  ntfyToken    = "";
String  ntfyPort     = "2586";// can be any port you want if local hosting

// -- URL query information from the printer
String printQuery = "/printer/objects/query?print_stats&display_status&extruder&heater_bed&toolhead";
uint8_t ntfyStallMin = 5;  // was 2 — too short even with position tracking
String printerINFO = "/printer/info";
String thePrintFile = "";  // filename of the currently printing file

bool show24HR = false;// show 24hr clock
Preferences prefs;  // settings in NVS
bool invertColours = false;  // true if black shows as white (some CYD panels need it)
uint8_t thumbColour = 0;     // 0 = slicer's colour, else from the web page list
bool thumbLayers = false;    // fill the thumbnail as layers finish
// Thumbnail colours, 0 = original (web page shows them as squares)
const uint8_t THUMB_RGB[][3] = {
  {0, 0, 0}, {82, 168, 189}, {0, 220, 235}, {60, 220, 90},
  {240, 220, 60}, {255, 150, 40}, {255, 110, 200}, {235, 235, 235}
};
const uint8_t THUMB_COLOURS = sizeof(THUMB_RGB) / 3;
const uint8_t THUMB_PANEL[3] = {70, 80, 95};  // grey card behind thumbnails, so black parts show
#define THUMB_LINE TFT_YELLOW  // layer fill: line on the layer printing now

// ── Screen saver ───────────────────────────────────────────
#define SCREENSAVER_MINUTES 10 //offline mins before Matrix rain shows up

// ── WiFi ───────────────────────────────────────────────────
#define PORTAL_TIMEOUT_MINUTES 10 // idle setup AP reboots to retry saved WiFi

// ---------------- GRAPHICS (in LittleFS /data folder) ----------------
#define OFFLINE_IMAGE "/Asleep.bmp"     // 24-bit BMP, 186 x 186
#define IDLE_IMAGE "/Idle.bmp"          // 24-bit BMP, 110 x 110
#define HEATING_IMAGE "/Heating.bmp"    // 24-bit BMP, 110 x 110
#define PRINTING_IMAGE "/Printing.bmp"  // 24-bit BMP, 110 x 110
#define SUCCESS_IMAGE "/Success.bmp"    // 24-bit BMP, 110 x 110
#define FAILURE_IMAGE "/Failure.bmp"    // 24-bit BMP, 96 x 96
#define CANCEL_IMAGE "/Cancelled.bmp"  // 24-bit BMP, 96 x 96
#define MAINT_IMAGE "/Maintenance.bmp"  // 24-bit BMP, up to 110 x 110, centred; idle picture + text if missing

// ---------------- FONTS (in LittleFS /data folder) ----------------
#define AA_FONT_SMALL "NotoSansBold15"  // 15 point sans serif bold
#define AA_FONT_LARGE "NotoSansBold36"  // 36 point sans serif bold

// maximums for bed temp and nozzle temp
uint8_t maxBedTemp = 120;
uint16_t maxNozzleTemp = 350;

// ---- setup for Klipper printers with heated chambers ----
bool hasChamber = false;
float chamberTemp = 0.0;
float chamberTarget = 0.0;
bool hasPurifier = false;    // U1 top cover fans
bool hasQidiExhaust = false;  // QIDI exhaust (fan3) and side fan (fan2)
uint8_t exhaustFan = 0, recircFan = 0;  // percent
String extraExtruders = "";  // "&extruder1&extruder2..." on multi-tool printers
String chamberSensorName = "";// depends what the brand calls their chamber

PNG png;
uint8_t *thumbBuffer = nullptr;
int thumbBufferSize = 0;
uint8_t *thumbKeep = nullptr;  // PNG kept for layer redraws
int thumbKeepLen = 0;

// ---------------- WEB PAGE TEMPLATE ----------------
// Placeholders: %IP%  %PORT%  %MBT%  %MNT%  %boxState%
const char printer_Info[] PROGMEM = R"rawliteral(
<form method="POST" action="/updatePrinterInfo">
  <div class="field">
    <label>%LBL_PRINTER_IP%</label>
    <input type="text" name="printerIP" value="%IP%">
  </div>
  <div class="field">
    <label>%LBL_PRINTER_PORT%</label>
    <input type="text" name="printerPort" value="%PORT%">
  </div>
  <div class="field">
    <label>%LBL_CLOCK24%</label>
    <label class="toggle">
      <input type="checkbox" name="show24HR" %boxState%>
      <span class="slider"></span>
    </label>
  </div>
  <div class="field">
    <div><label>%LBL_INVERT%</label><div class="hint">%LBL_INVERT_HINT%</div></div>
    <label class="toggle">
      <input type="checkbox" name="invertColours" %invertState%>
      <span class="slider"></span>
    </label>
  </div>
  <div class="field">
    <label>%LBL_THUMB_COLOUR%</label>
    %THUMB_COLOUR%
  </div>
  <div class="field">
    <div><label>%LBL_THUMB_LAYERS%</label><div class="hint">%LBL_THUMB_LAYERS_HINT%</div></div>
    <label class="toggle">
      <input type="checkbox" name="thumbLayers" %thumbLayersState%>
      <span class="slider"></span>
    </label>
  </div>
  <div class="field">
    <label>%LBL_TZ_OVERRIDE%</label>
    %TZ_OVERRIDE%
  </div>
)rawliteral";

// ============================================================
//  MAIN WEB PAGE TEMPLATE — stored in flash
// ============================================================
const char HTML_TEMPLATE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html>
<head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>%TITLE_NAME%</title>
<style>
* { box-sizing: border-box; margin: 0; padding: 0; }
body { font-family: Helvetica, sans-serif; background: #1a1a1a; color: #ccc; }
.container { max-width: 800px; margin: 0 auto; padding: 20px; }
header { text-align: center; padding: 30px 0 20px; }
header h1 { font-size: 2em; color: #00bcd4; margin-bottom: 6px; }
header .app { font-size: 1em; color: #00bcd4; margin-bottom: 6px; }
header h3 { font-size: 1em; color: #666; font-weight: normal; }
header h4 { font-size: 0.9em; color: #555; font-weight: normal; margin-top: 4px; }
.card { background: #252525; border-radius: 12px; padding: 24px; margin-bottom: 20px; border: 1px solid #333; }
.card h2 { font-size: 0.8em; color: #00bcd4; text-transform: uppercase; letter-spacing: 2px; margin-bottom: 16px; }
.field { display: flex; align-items: center; justify-content: space-between; padding: 12px 0; border-bottom: 1px solid #333; }
.field:last-of-type { border-bottom: none; }
.field label { font-size: 0.95em; color: #ccc; }
.field input[type=text] { width: 180px; padding: 8px 12px; background: #333; border: 1px solid #444; border-radius: 6px; font-size: 0.95em; color: #fff; }
.field input[type=text]:focus { outline: none; border-color: #00bcd4; }
.field select { padding: 8px 12px; background: #333; border: 1px solid #444; border-radius: 6px; font-size: 0.95em; color: #fff; }
.tzbox { display: flex; align-items: center; gap: 10px; }
.swatches { display: flex; flex-wrap: wrap; justify-content: flex-end; gap: 8px; max-width: 60%; }
.sw input { display: none; }
.sw span { display: block; width: 28px; height: 28px; border-radius: 6px; border: 2px solid #444; cursor: pointer; }
.sw input:checked + span { border-color: #fff; box-shadow: 0 0 0 2px #fff; }
.tzrecv { font-size: 0.8em; color: #888; margin-top: 4px; text-align: right; }
.hint { font-size: 0.8em; color: #888; margin-top: 4px; }
.toggle { position: relative; width: 46px; height: 26px; }
.toggle input { opacity: 0; width: 0; height: 0; }
.slider { position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0; background: #444; border-radius: 26px; transition: 0.3s; }
.slider:before { position: absolute; content: ''; height: 20px; width: 20px; left: 3px; bottom: 3px; background: white; border-radius: 50%; transition: 0.3s; }
input:checked + .slider { background: #00bcd4; }
input:checked + .slider:before { transform: translateX(20px); }
.btn { display: block; width: 100%; padding: 14px; border: none; border-radius: 8px; font-size: 1em; font-weight: bold; cursor: pointer; margin-top: 16px; letter-spacing: 1px; }
.btn-update { background: #00bcd4; color: #111; }
.btn-update:hover { background: #00acc1; }
.btn-reset { background: #c0392b; color: white; }
.btn-reset:hover { background: #a93226; }
.mbg{display:none;position:fixed;inset:0;background:rgba(0,0,0,.75);z-index:200;align-items:center;justify-content:center}
.mbg.open{display:flex}
.modal{background:#252525;border:1px solid #c0392b;border-radius:12px;padding:28px 24px;max-width:340px;width:90%;text-align:center}
.modal h3{color:#c0392b;margin-bottom:12px;font-size:17px}
.modal p{color:#888;font-size:14px;margin-bottom:20px;line-height:1.5}
.mbtns{display:flex;gap:10px;justify-content:center}
.mok{background:#c0392b;border:none;color:#fff;padding:9px 22px;border-radius:7px;font-size:14px;font-weight:600;cursor:pointer}
.mno{background:transparent;border:1px solid #888;color:#888;padding:9px 22px;border-radius:7px;font-size:14px;cursor:pointer}
.modal.okm{border-color:#4caf50;cursor:pointer}.modal.okm h3{color:#81c784;margin-bottom:20px}
.mok.okb{background:#4caf50}
</style></head>
<body><div class="container">
<div class='mbg' id='wm'><div class='modal'>
<h3>%WIFI_RESET_TITLE%</h3>
<p>%WIFI_RESET_BODY%</p>
<div class='mbtns'>
<button class='mok' onclick='window.location="/wifiReset"'>%WIFI_RESET_YES%</button>
<button class='mno' onclick='document.getElementById("wm").classList.remove("open")'>%WIFI_RESET_CANCEL%</button>
</div></div></div>
<div class='mbg' id='mm'><div class='modal okm'>
<h3>%MAINT_DONE_TITLE%</h3>
<p>%MAINT_DONE_BODY%</p>
<div class='mbtns'>
<button class='mok okb' onclick='window.location="/maintDone"'>%MAINT_DONE_YES%</button>
<button class='mno' onclick='document.getElementById("mm").classList.remove("open")'>%WIFI_RESET_CANCEL%</button>
</div></div></div>
<header>
<h1>%TITLE_NAME%</h1>
%APP_NAME%
<h3>WabbitWanch Design</h3>
<h4>Version %VERSION% &nbsp;&bull;&nbsp; WiFi %WIFI_QUALITY%%</h4>
</header>
%SAVED_POPUP%
<div class="card">
<h2>%SEC_PRINTER%</h2>
%PRINTER_SETUP%
</div>
<div class="card">
<h2>%SEC_NTFY%</h2>
<div class="field"><label>%NTFY_ENABLED%</label>
<label class="toggle"><input type="checkbox" name="ntfyEnabled"%NTFY_ENABLED_CHECKED%><span class="slider"></span></label></div>
<div class="field"><label>%NTFY_SERVER%</label>
<input type="text" name="ntfyServer" value="%NTFY_SERVER_VAL%"></div>
<div class="field"><label>%NTFY_PORT%</label>
<input type="text" name="ntfyPort" value="%NTFY_PORT_VAL%"></div>
<div class="field"><label>%NTFY_TOPIC%</label>
<input type="text" name="ntfyTopic" value="%NTFY_TOPIC_VAL%"></div>
<div class="field"><label>%NTFY_TOKEN%</label>
<input type="text" name="ntfyToken" value="%NTFY_TOKEN_VAL%"></div>
<div class="field"><label>%NTFY_STALL_MIN%</label>
<input type="text" name="ntfyStallMin" value="%NTFY_STALL_MIN_VAL%"></div>
</div>
<div class="card">
<h2>%SEC_MAINT%</h2>
<div class="field"><div><label>%MAINT_HOURS%</label><div class="hint">%MAINT_OFF%</div></div>
<input type="text" name="maintHours" value="%MAINT_HOURS_VAL%"></div>
<div class="field"><div><label>%MAINT_MONTHS%</label><div class="hint">%MAINT_OFF%</div></div>
<input type="text" name="maintMonths" value="%MAINT_MONTHS_VAL%"></div>
<div class="field"><div class="hint">%MAINT_STATUS%</div>
<button class="mok okb" type="button" onclick="document.getElementById('mm').classList.add('open')">%MAINT_DONE_BTN%</button></div>
</div>
<button class="btn btn-update" type="submit">%SAVE_BTN%</button>
</form>
<div class="card">
<h2>%SEC_WIFI%</h2>
<button class="btn btn-reset" onclick="document.getElementById('wm').classList.add('open')">%WIFI_RESET_BTN%</button>
</div>
</div></body></html>
)rawliteral";
