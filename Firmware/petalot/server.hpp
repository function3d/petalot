#pragma once

// ============================================================================
// INCLUDES (ESP32 / ESP8266 compatible)
// ============================================================================
#ifdef ESP32
  #include <AsyncTCP.h>
#elif defined(ESP8266)
  #include <ESPAsyncTCP.h>
#endif
#include <ESPAsyncWebServer.h>
#include <ESPAsyncHTTPUpdateServer.h>

#include "web_ui.h"
#include "web_ui_gz.h"

// ============================================================================
// GLOBAL SERVER OBJECTS
// ============================================================================
AsyncWebServer server(80);
ESPAsyncHTTPUpdateServer httpUpdater;

// ============================================================================
// OPTIONAL WEB AUTH
// Define WEB_USER/WEB_PASSWORD before including this file to require a login
// on /set, /reset and /update. Empty password = auth disabled (default).
// ============================================================================
#ifndef WEB_USER
  #define WEB_USER "admin"
#endif
#ifndef WEB_PASSWORD
  #define WEB_PASSWORD ""
#endif

static bool isAuthorized(AsyncWebServerRequest *request) {
  if (WEB_PASSWORD[0] == '\0') return true;
  return request->authenticate(WEB_USER, WEB_PASSWORD);
}

// ============================================================================
// HANDLERS
// ============================================================================
void handleNotFound(AsyncWebServerRequest *request) {
  request->send(404, "text/plain", "Not found");
}

// The PCB gate for firmware uploads runs in the browser: web_ui.h scans the
// downloaded .bin for the embedded "PETALOT-PCB-<pcb>" marker (PCB_MAGIC in
// conf.hpp) before POSTing it to /update. The old server-side stream gate
// (/updatecheck) reported a mismatch on real hardware even for correct
// binaries, so it was removed rather than kept as a broken safety net.

void tele(AsyncWebServerRequest *request) {
  StaticJsonDocument<640> teleData;
  teleData["status"]        = (status == "working") ? ((stepper.motorEnabled) ? 2 : 1) : 0;
  teleData["T"]             = T;
  teleData["AR"]            = AR;
  teleData["To"]            = To;
  teleData["Vo"]            = Vo;
  teleData["F"]             = F;
  teleData["Fenable"]       = Fenable;
  teleData["Ft"]            = Ft;
  teleData["Fs"]            = Fs;
  teleData["Tt"]            = Tt;
  teleData["Ts"]            = Ts;
  teleData["Bt"]            = Bt;
  teleData["maxFs"]         = maxFs;
  teleData["lastFs"]        = lastFs;
  teleData["LastStopReason"] = LastStopReason;
  teleData["Output"]        = String(map((int)Output, 0, 255, 0, 100)) + "%";
  String r;
  serializeJson(teleData, r);
  AsyncWebServerResponse *response = request->beginResponse(200, "application/json", r);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void get(AsyncWebServerRequest *request) {
  AsyncWebServerResponse *response = request->beginResponse(200, "application/json", printConf());
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void reset(AsyncWebServerRequest *request) {
  if (!isAuthorized(request)) {
    request->requestAuthentication();
    return;
  }
  bool wipeStats = request->arg("stats") == "1";
  request->redirect("/");
  wipeStats ? factoryReset(true) : factoryReset();
}

void resetStatsReq(AsyncWebServerRequest *request) {
  if (!isAuthorized(request)) {
    request->requestAuthentication();
    return;
  }
  resetStats();
  tele(request);
}
void set(AsyncWebServerRequest *request) {
  if (!isAuthorized(request)) {
    request->requestAuthentication();
    return;
  }

  // Single +/- actions keep the live telemetry response
  String ToChange = request->arg("To");
  if (ToChange != "") {
    if (ToChange.toInt() + To <= maxT && ToChange.toInt() + To >= minT) {
      int dTo = ToChange.toInt();
      To += dTo;
      saveConfiguration(false);
      // A higher target needs time: rearm the heater watchdog from the live
      // T instead of letting the old reference plus the moved threshold trip.
      if (dTo > 0) heatWatchRearm();
    }
    tele(request);
    return;
  }

  String VoChange = request->arg("Vo");
  if (VoChange != "") {
    if (VoChange.toInt() + Vo <= maxV && VoChange.toInt() + Vo >= minV) {
      Vo += VoChange.toInt();
      saveConfiguration(false);
    }
    tele(request);
    return;
  }

  String statusChange = request->arg("status");
  if (statusChange != "") {
    if (statusChange.toFloat() || statusChange == "1" || statusChange == "true") start();
    else stop();
    saveConfiguration(false);
    tele(request);
    return;
  }

  String FeChange = request->arg("Fenable");
  if (FeChange != "") {
    Fenable = (FeChange.toFloat() || FeChange == "true");
    saveConfiguration(false);
    tele(request);
    return;
  }

  // Bulk update of settings form fields
  if (request->hasArg("GearRatio")) GearRatio = request->arg("GearRatio").toDouble();
  if (request->hasArg("DriveCmPerRev")) DriveCmPerRev = request->arg("DriveCmPerRev").toDouble();
  sanitizeDriveCalibration();
  if (request->hasArg("Gate")) Gate = request->arg("Gate").toInt();
  if (request->hasArg("TOffset")) TOffset = request->arg("TOffset").toInt();
  if (request->hasArg("HYS")) HYS = request->arg("HYS").toDouble();
  if (request->hasArg("RAMP")) RAMP = request->arg("RAMP").toDouble();
  if (request->hasArg("HOLD")) HOLD = request->arg("HOLD").toDouble();
  if (request->hasArg("Kp")) Kp = request->arg("Kp").toDouble();
  if (request->hasArg("Ki")) Ki = request->arg("Ki").toDouble();
  if (request->hasArg("Kd")) Kd = request->arg("Kd").toDouble();
  if (request->hasArg("ControlMode")) ControlMode = request->arg("ControlMode").toInt();

  if (request->hasArg("StartOnPower")) StartOnPower = (request->arg("StartOnPower") == "true");
  if (request->hasArg("MotorOnTo")) MotorOnTo = (request->arg("MotorOnTo") == "true");
  if (request->hasArg("UseDisplay")) UseDisplay = (request->arg("UseDisplay") == "true");
  if (request->hasArg("UseDisplay")) displayInitialized = false;

  if (request->hasArg("DeviceName")) DeviceName = sanitizeDeviceName(request->arg("DeviceName"));
  if (request->hasArg("APPassword")) {
    String ap = request->arg("APPassword");
    if (apPasswordValid(ap)) APPassword = ap;
    else msg = "AP password must be 8-63 characters or empty";
  }
  if (request->hasArg("ssid")) request->arg("ssid").toCharArray(ssid, sizeof(ssid));
  if (request->hasArg("password")) request->arg("password").toCharArray(password, sizeof(password));
  if (request->hasArg("LocalIP")) LocalIP = request->arg("LocalIP");
  if (request->hasArg("Subnet")) Subnet = request->arg("Subnet");
  if (request->hasArg("Gateway")) Gateway = request->arg("Gateway");
  if (request->hasArg("Stopdelay")) Stopdelay = request->arg("Stopdelay").toInt();
  if (request->hasArg("Maxtime")) Maxtime = request->arg("Maxtime").toInt();
  if (request->hasArg("NoFilamentTime")) NoFilamentTime = request->arg("NoFilamentTime").toInt();

  // Strip-watch. StripWatch comes from the settings checkbox; the tuning
  // values stay available through /set for calibration without a reflash.
  if (request->hasArg("StripWatch")) StripWatch = (request->arg("StripWatch") == "true" || request->arg("StripWatch") == "1");
  if (request->hasArg("StripMinVo")) StripMinVo = request->arg("StripMinVo").toInt();
  if (request->hasArg("StripHoldS")) StripHoldS = request->arg("StripHoldS").toInt();
  if (request->hasArg("StripSettleS")) StripSettleS = request->arg("StripSettleS").toInt();
  if (request->hasArg("StripArmS")) StripArmS = request->arg("StripArmS").toInt();
  sanitizeStripWatch();

  if (request->arg("reboot") == "1") {
    saveConfiguration(true);
  } else {
    saveConfiguration(false);
    loadConfiguration();
    stepper.applyCalibration();
  }
  get(request);
}

void handleRoot(AsyncWebServerRequest *request) {
  String etag = request->header("If-None-Match");
  if (!etag.isEmpty() && strcmp_P(etag.c_str(), INDEX_HTML_ETAG) == 0) {
    request->send(304, "text/html", "");
    return;
  }
  AsyncWebServerResponse *response =
    request->beginResponse_P(200, "text/html", INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
  response->addHeader("Content-Encoding", "gzip");
  response->addHeader("ETag", INDEX_HTML_ETAG);
  response->addHeader("Cache-Control", "public, no-cache");
  request->send(response);
}

// ============================================================================
// /SCAN (Wi-Fi list for the settings picker)
// Async scan so the main loop keeps regulating the heater; the UI polls until
// the result is ready. Only allowed while the machine is stopped.
// ============================================================================
void handleScan(AsyncWebServerRequest *request) {
  if (request->hasArg("start")) {
    if (status == "working") {
      request->send(200, "application/json", "{\"error\":\"running\"}");
      return;
    }
    if (apmode) {
      // Scanning needs the station interface; AP_STA keeps the AP clients up.
#if defined(ESP8266)
      if (WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_AP_STA);
#elif defined(ESP32)
      if (WiFi.getMode() != WIFI_MODE_APSTA) WiFi.mode(WIFI_MODE_APSTA);
#endif
    }
    WiFi.scanDelete();
    WiFi.scanNetworks(true, true);
    request->send(200, "application/json", "{\"scanning\":true}");
    return;
  }

  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    request->send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  if (n == WIFI_SCAN_FAILED) {
    WiFi.scanDelete();
    request->send(200, "application/json", "{\"error\":\"failed\"}");
    return;
  }

  String json = "[";
  for (int i = 0; i < n; i++) {
    if (i) json += ',';
    String s = WiFi.SSID(i);
    s.replace("\\", "\\\\");
    s.replace("\"", "\\\"");
    json += "{\"ssid\":\"" + s + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
            ",\"enc\":" + String(WiFi.encryptionType(i) != 0 ? 1 : 0) + "}";
  }
  json += "]";
  WiFi.scanDelete();
  request->send(200, "application/json", json);
}

// ============================================================================
// SERVER INIT
// ============================================================================
void InitServer() {
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods", "GET, POST");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "Content-Type");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/get", HTTP_GET, get);
  server.on("/tele", HTTP_GET, tele);
  server.on("/set", HTTP_GET, set);
  server.on("/scan", HTTP_GET, handleScan);
  server.on("/reset", HTTP_GET, reset);
  server.on("/resetstats", HTTP_GET, resetStatsReq);

  server.onNotFound(handleNotFound);

  httpUpdater.setup(&server, WEB_USER, WEB_PASSWORD);
  server.begin();
}

void serverTask() {}