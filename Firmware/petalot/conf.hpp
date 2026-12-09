#pragma once

#include <ArduinoJson.h>
#include <LittleFS.h>

String msg;
String status;
double To;
int Vo = 0;
bool Fenable = true;  //filament sensor enabled
double T;             //current temp
int Gate;
int MaxGate;
double HYS = 0.5;   // deadband below To before reheating (°C)
double RAMP = 6;    // approach ramp window above the deadband (°C)
double HOLD = 28;   // minimum hold duty (%) near the target so To is reachable
double Kp = 5.0;    // PID proportional gain (Heating control = PID)
double Ki = 0.11;   // PID integral gain, output per °C·s (PID only)
double Kd = 15.0;   // PID derivative gain on filtered dT/dt (PID only)
int ControlMode = 0; // Heating control: 0 = PID (default), 1 = bang-bang
int TOffset = 0;
bool MotorOnTo = 0;
bool StartOnPower = 1;
int maxT = 240;
int minT = 180;
int workT = 210;
int maxV = 35;
int minV = 5;
int workV = 25;
String LocalIP;
String Gateway;
int Stopdelay = 14;
int Maxtime = 120;
int NoFilamentTime = 6;
bool UseDisplay = 0;
String Subnet;
char ssid[64];
char password[64];
String DeviceName = "";
String APPassword = "";
String LastStopReason = "";
int pcbVer = 0; // Registered PCB version (locked at first boot)

// Mechanical calibration. The gearbox ratio is motor revolutions per output
// revolution; DriveCmPerRev is how much filament one output revolution pushes.
// The gearbox is a machine setting, not a board revision: every PCB defaults to
// 1:46 and any retrofit (1:50 included) is set in Settings.
// TODO: switch this default to 50.0 in a future firmware version.
#define GEAR_RATIO_DEFAULT 46.0
#define DRIVE_CM_PER_REV_DEFAULT 29.0
#define GEAR_RATIO_MIN 10.0
#define GEAR_RATIO_MAX 100.0
#define DRIVE_CM_PER_REV_MIN 5.0
#define DRIVE_CM_PER_REV_MAX 100.0

double GearRatio = GEAR_RATIO_DEFAULT;
double DriveCmPerRev = DRIVE_CM_PER_REV_DEFAULT;

// Strip-break detection. The heater duty needed to hold To drops when the PET
// strip stops moving. StripWatch enables the stop; StripMinVo skips speeds
// where the load change is too small to measure; StripHoldS is how long the
// drop must persist before the machine stops.
#define STRIP_WATCH_DEFAULT true
#define STRIP_MIN_VO_DEFAULT 15
#define STRIP_HOLD_S_DEFAULT 20
#define STRIP_SETTLE_S_DEFAULT 60
#define STRIP_ARM_S_DEFAULT 60
bool StripWatch = STRIP_WATCH_DEFAULT;
int StripMinVo = STRIP_MIN_VO_DEFAULT;
int StripHoldS = STRIP_HOLD_S_DEFAULT;
int StripSettleS = STRIP_SETTLE_S_DEFAULT;
int StripArmS = STRIP_ARM_S_DEFAULT;

void sanitizeStripWatch() {
  if (StripMinVo < minV) StripMinVo = minV;
  if (StripMinVo > maxV) StripMinVo = maxV;
  if (StripHoldS < 10) StripHoldS = 10;
  if (StripHoldS > 120) StripHoldS = 120;
  if (StripSettleS < 0) StripSettleS = 0;
  if (StripSettleS > 600) StripSettleS = 600;
  if (StripArmS < 10) StripArmS = 10;
  if (StripArmS > 600) StripArmS = 600;
}

void sanitizeDriveCalibration() {
  if (GearRatio < GEAR_RATIO_MIN) GearRatio = GEAR_RATIO_MIN;
  if (GearRatio > GEAR_RATIO_MAX) GearRatio = GEAR_RATIO_MAX;
  if (DriveCmPerRev < DRIVE_CM_PER_REV_MIN) DriveCmPerRev = DRIVE_CM_PER_REV_MIN;
  if (DriveCmPerRev > DRIVE_CM_PER_REV_MAX) DriveCmPerRev = DRIVE_CM_PER_REV_MAX;
}

// Device name: shown in the UI header and appended to AP_PREFIX to build the
// Wi-Fi AP SSID. An SSID is 32 chars max, so the name is capped at 24.
#define AP_PREFIX "PETALOT-"
#define DEVICE_NAME_MAX 24

// Keep only characters that are safe in an SSID and in the UI/Android clients.
String sanitizeDeviceName(const String &in) {
  String out;
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_') out += c;
  }
  if (out.length() > DEVICE_NAME_MAX) out = out.substring(0, DEVICE_NAME_MAX);
  return out;
}

// Password for the PETALOT- access point. WPA2 requires 8-63 characters; an
// empty value keeps the AP open. This is unrelated to the home Wi-Fi password.
#define AP_PASSWORD_MIN 8
#define AP_PASSWORD_MAX 63

bool apPasswordValid(const String &p) {
  if (p.length() == 0) return true;
  if (p.length() < AP_PASSWORD_MIN || p.length() > AP_PASSWORD_MAX) return false;
  for (size_t i = 0; i < p.length(); i++) {
    char c = p[i];
    if (c < 32 || c > 126) return false;  // WPA2 accepts printable ASCII only
  }
  return true;
}

// Embedded marker so the web UI can identify the PCB version of a binary
// before uploading it. Kept in the image even with --gc-sections.
#define STRINGIFY_(x) #x
#define STRINGIFY(x) STRINGIFY_(x)
const char PCB_MAGIC[] PROGMEM __attribute__((used)) = "PETALOT-PCB-" STRINGIFY(PCB);

String apSsidName();  // defined in wifi.hpp: AP_PREFIX + DeviceName or MAC tail

StaticJsonDocument<1536> doc;

String printConf(bool plus = true) {
  String confString;
  StaticJsonDocument<1536> conf;
  conf = doc;
  conf["apSsid"] = apSsidName();
  // Always report the PCB of the running binary, never the value that was
  // saved by whichever firmware wrote the config file last. The UI compares it
  // with pcbVer (the registered board) to spot a wrong-flavour flash.
  conf["fwPcb"] = PCB;
  if (plus) {
    conf["version"] = version;
    conf["minT"] = minT;
    conf["maxT"] = maxT;
    conf["minV"] = minV;
    conf["maxV"] = maxV;
  } else {
    conf.remove("version");
    conf.remove("minT");
    conf.remove("maxT");
    conf.remove("minV");
    conf.remove("maxV");
  }
  serializeJson(conf, confString);
  return confString;
}

void saveConfiguration(bool reset = true) {
  LittleFS.remove("/config.json");
  File file = LittleFS.open("/config.json", "w");
  if (!file) {
    msg = "Failed to create file";
    return;
  }
  doc["To"] = To;
  doc["Vo"] = Vo;
  doc["GearRatio"] = GearRatio;
  doc["DriveCmPerRev"] = DriveCmPerRev;
  doc["StripWatch"] = StripWatch;
  doc["StripMinVo"] = StripMinVo;
  doc["StripHoldS"] = StripHoldS;
  doc["StripSettleS"] = StripSettleS;
  doc["StripArmS"] = StripArmS;
  doc["Fenable"] = Fenable;
  doc["ssid"] = ssid;
  doc["password"] = password;
  doc["DeviceName"] = DeviceName;
  doc["APPassword"] = APPassword;
  doc["LocalIP"] = LocalIP;
  doc["Subnet"] = Subnet;
  doc["Gateway"] = Gateway;
  doc["Gate"] = Gate;
  doc["MaxGate"] = MaxGate;
  doc["HYS"] = HYS;
  doc["RAMP"] = RAMP;
  doc["HOLD"] = HOLD;
  doc["Kp"] = Kp;
  doc["Ki"] = Ki;
  doc["Kd"] = Kd;
  doc["ControlMode"] = ControlMode;
  doc["TOffset"] = TOffset;
  doc["Stopdelay"] = Stopdelay;
  doc["Maxtime"] = Maxtime;
  doc["NoFilamentTime"] = NoFilamentTime;
  doc["UseDisplay"] = UseDisplay;
  doc["StartOnPower"] = StartOnPower;
  doc["MotorOnTo"] = MotorOnTo;
  if (pcbVer > 0) doc["pcbVer"] = pcbVer;
  // PCB baked into the running binary. pcbVer stays the registered hardware;
  // this one is what the UI uses to pick and validate the update binary.
  doc["fwPcb"] = PCB;
  if (serializeJson(doc, file) == 0) {
    msg = "Failed to write to file";
  }
  Serial.println(printConf(false));
  file.close();
  if (reset) {
    analogWrite(PIN_HEATER, 0);
    ESP.restart();
  }
}

void resetConfiguration() {
  Serial.println("reset");
  strcpy(ssid, "");
  strcpy(password, "");
  DeviceName = "";
  APPassword = "";
  To = workT;
  Vo = workV;
  GearRatio = GEAR_RATIO_DEFAULT;
  DriveCmPerRev = DRIVE_CM_PER_REV_DEFAULT;
  StripWatch = STRIP_WATCH_DEFAULT;
  StripMinVo = STRIP_MIN_VO_DEFAULT;
  StripHoldS = STRIP_HOLD_S_DEFAULT;
  StripSettleS = STRIP_SETTLE_S_DEFAULT;
  StripArmS = STRIP_ARM_S_DEFAULT;
  Fenable = true;
  LocalIP = "";
  Subnet = "";
  Gateway = "";
  Gate = 50;
  MaxGate = 255;
  HYS = 0.5;
  RAMP = 6;
  HOLD = 28;
  Kp = 5.0;
  Ki = 0.11;
  Kd = 15.0;
  ControlMode = 0;
  TOffset = 0;
  Stopdelay = 14;
  Maxtime = 120;
  NoFilamentTime = 6;
  UseDisplay = 0;
  StartOnPower = 1;
  MotorOnTo = 0;
}

void loadConfiguration(bool reset = false) {
  File file = LittleFS.open("/config.json", "r");
  if (!file) {
    msg = "Failed to open /config.json";
    Serial.println("Failed to open /config.json");
    resetConfiguration();
    saveConfiguration(false);
    return;
  }
  DeserializationError error = deserializeJson(doc, file);
  file.close();
  if (error) {
    msg = "Failed to read file, using default configuration";
    Serial.println("Failed to read file, using default configuration");
    resetConfiguration();
    saveConfiguration(false);
    return;
  }

  strlcpy(ssid,
          doc["ssid"],
          sizeof(ssid));

  strlcpy(password,
          doc["password"],
          sizeof(password));

  DeviceName = sanitizeDeviceName(doc["DeviceName"] | "");
  doc["DeviceName"] = DeviceName;

  APPassword = doc["APPassword"] | "";
  if (!apPasswordValid(APPassword)) APPassword = "";
  doc["APPassword"] = APPassword;

  To = doc["To"] | workT;
  Vo = doc["Vo"] | workV;
  GearRatio = doc["GearRatio"] | GEAR_RATIO_DEFAULT;
  DriveCmPerRev = doc["DriveCmPerRev"] | DRIVE_CM_PER_REV_DEFAULT;
  sanitizeDriveCalibration();
  doc["GearRatio"] = GearRatio;
  doc["DriveCmPerRev"] = DriveCmPerRev;

  StripWatch = doc["StripWatch"] | STRIP_WATCH_DEFAULT;
  StripMinVo = doc["StripMinVo"] | STRIP_MIN_VO_DEFAULT;
  StripHoldS = doc["StripHoldS"] | STRIP_HOLD_S_DEFAULT;
  StripSettleS = doc["StripSettleS"] | STRIP_SETTLE_S_DEFAULT;
  StripArmS = doc["StripArmS"] | STRIP_ARM_S_DEFAULT;
  sanitizeStripWatch();
  doc["StripWatch"] = StripWatch;
  doc["StripMinVo"] = StripMinVo;
  doc["StripHoldS"] = StripHoldS;
  doc["StripSettleS"] = StripSettleS;
  doc["StripArmS"] = StripArmS;

  Fenable = doc["Fenable"];
  LocalIP = doc["LocalIP"] | "";
  Subnet = doc["Subnet"] | "";
  Gateway = doc["Gateway"] | "";
  if (doc.containsKey("Gate"))
    Gate = doc["Gate"];
  else {
    Gate = 50;
    doc["Gate"] = Gate;
  }
  if (doc.containsKey("MaxGate"))
    MaxGate = doc["MaxGate"];
  else {
    MaxGate = 255;
    doc["MaxGate"] = MaxGate;
  }
  if (doc.containsKey("HYS"))
    HYS = doc["HYS"];
  else {
    HYS = 0.5;
    doc["HYS"] = HYS;
  }
  if (doc.containsKey("RAMP"))
    RAMP = doc["RAMP"];
  else {
    RAMP = 6;
    doc["RAMP"] = RAMP;
  }
  if (doc.containsKey("HOLD"))
    HOLD = doc["HOLD"];
  else {
    HOLD = 28;
    doc["HOLD"] = HOLD;
  }
  if (doc.containsKey("Kp"))
    Kp = doc["Kp"];
  else {
    Kp = 5.0;
    doc["Kp"] = Kp;
  }
  if (doc.containsKey("Ki"))
    Ki = doc["Ki"];
  else {
    Ki = 0.11;
    doc["Ki"] = Ki;
  }
  if (doc.containsKey("Kd"))
    Kd = doc["Kd"];
  else {
    Kd = 15.0;
    doc["Kd"] = Kd;
  }
  if (doc.containsKey("ControlMode"))
    ControlMode = doc["ControlMode"];
  else {
    ControlMode = 0;
    doc["ControlMode"] = ControlMode;
  }
  if (HYS < 0) HYS = 0;
  if (RAMP < 1) RAMP = 1;
  if (HOLD < 0) HOLD = 0;
  if (HOLD > 100) HOLD = 100;
  if (Kp < 0) Kp = 0;
  if (Ki < 0) Ki = 0;
  if (Kd < 0) Kd = 0;
  if (ControlMode < 0) ControlMode = 0;
  if (ControlMode > 1) ControlMode = 1;
  
  if (doc.containsKey("TOffset"))
    TOffset = doc["TOffset"];
  else {
    TOffset = 0;
    doc["TOffset"] = TOffset;
  }
  Stopdelay = doc["Stopdelay"] | 14;
  Maxtime = doc["Maxtime"] | 120;
  NoFilamentTime = doc["NoFilamentTime"] | 6;
  if (doc.containsKey("UseDisplay"))
    UseDisplay = doc["UseDisplay"];
  else {
    UseDisplay = 0;
    doc["UseDisplay"] = UseDisplay;
  }
  if (doc.containsKey("StartOnPower"))
    StartOnPower = doc["StartOnPower"];
  else {
    StartOnPower = 1;
    doc["StartOnPower"] = StartOnPower;
  }
  if (doc.containsKey("MotorOnTo"))
    MotorOnTo = doc["MotorOnTo"];
  else {
    MotorOnTo = 0;
    doc["MotorOnTo"] = MotorOnTo;
  }
  if (doc.containsKey("pcbVer"))
    pcbVer = doc["pcbVer"];
  else
    pcbVer = 0;
}

void factoryReset(bool stats = false) {
  analogWrite(PIN_HEATER, 0);
  int TOffset_old = TOffset;
  int workT_old = workT;
  double GearRatio_old = GearRatio;
  double DriveCmPerRev_old = DriveCmPerRev;
  bool StripWatch_old = StripWatch;
  int StripMinVo_old = StripMinVo;
  int StripHoldS_old = StripHoldS;
  int StripSettleS_old = StripSettleS;
  int StripArmS_old = StripArmS;
  double HYS_old = HYS;
  double RAMP_old = RAMP;
  double HOLD_old = HOLD;
  double Kp_old = Kp;
  double Ki_old = Ki;
  double Kd_old = Kd;
  int ControlMode_old = ControlMode;
  resetConfiguration();
  TOffset = TOffset_old;
  workT = workT_old;
  GearRatio = GearRatio_old;
  DriveCmPerRev = DriveCmPerRev_old;
  StripWatch = StripWatch_old;
  StripMinVo = StripMinVo_old;
  StripHoldS = StripHoldS_old;
  StripSettleS = StripSettleS_old;
  StripArmS = StripArmS_old;
  HYS = HYS_old;
  RAMP = RAMP_old;
  HOLD = HOLD_old;
  Kp = Kp_old;
  Ki = Ki_old;
  Kd = Kd_old;
  ControlMode = ControlMode_old;
  saveConfiguration(false);
  if (stats) {
    LittleFS.remove("/stats.json");
    ESP.restart();
  }
}

// Implemented in hotend.hpp, which is included after this file.
void stripCommand(const String &arg);

void readConfigurationSerial() {
  if (Serial.available() > 0) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) {
      return;
    }

    if (line.equalsIgnoreCase("conf")) {
      Serial.println();
      Serial.println("To: Temperature");
      Serial.println("Vo: Speed");
      Serial.println("GearRatio: Motor revolutions per output revolution (46 standard, 50 new gearbox)");
      Serial.println("DriveCmPerRev: Filament centimetres per output revolution (default 29)");
      Serial.println("StripWatch: Stop when heater duty drops (1 on, 0 off)");
      Serial.println("StripMinVo: Minimum speed for strip-break detection (default 15)");
      Serial.println("StripHoldS: Seconds the duty drop must last before stopping (default 20)");
      Serial.println("StripSettleS: Seconds after start before strip watch can arm (default 60)");
      Serial.println("StripArmS: Seconds of stable gates before strip watch arms (default 60)");
      Serial.println("Fenable: Filament enabled");
      Serial.println("Gate: Target approach gate drive percentage relative to MaxGate");
      Serial.println("MaxGate: Maximum MOSFET gate drive limit (0-255)");
      Serial.println("HYS: Deadband below target temp before reheating (deg C)");
      Serial.println("RAMP: Approach ramp window above the deadband (deg C)");
      Serial.println("HOLD: Minimum hold duty near the target so To is reachable (%)");
      Serial.println("ControlMode: Heating control, 0 = PID, 1 = bang-bang");
      Serial.println("Kp: PID proportional gain (lower it if the temp oscillates)");
      Serial.println("Ki: PID integral gain per degC per second (raise it if the temp stays below the target)");
      Serial.println("Kd: PID derivative gain on filtered dT/dt (raise it if the temp oscillates)");
      Serial.println("TOffset: Temperature Offset");
      Serial.println("Stopdelay: Stop Delay (s)");
      Serial.println("Maxtime: Max Time (min)");
      Serial.println("NoFilamentTime: Minutes to stop if no filament is detected");
      Serial.println("UseDisplay: Use OLED display");
      Serial.println("StartOnPower: Start up at power on");
      Serial.println("MotorOnTo: Motor starting at target temperature");
      Serial.println("ssid: SSID");
      Serial.println("password: SSID Password");
      Serial.println("DeviceName: Device name (header + Wi-Fi AP suffix, max 24 chars)");
      Serial.println("APPassword: PETALOT- access point password (8-63 chars, empty = open AP)");
      Serial.println("LocalIP: IP address");
      Serial.println("Gateway: Gateway address");
      Serial.println("Subnet: Subnet mask");
      Serial.println("pcbVer: Registered PCB version (locked at first boot)");
      Serial.println(printConf(true));
      return;
    }

    if (line.equalsIgnoreCase("reset")) {
      Serial.println("Resetting configuration...");
      resetConfiguration();
      saveConfiguration(true);  // reboots
      return;
    }

    if (line.startsWith("strip")) {
      stripCommand(line.substring(5));
      return;
    }

    if (!line.startsWith("{")) {
      Serial.println("Unknown command. Type 'conf', 'reset', 'strip [on|off]', or send a JSON config");
      return;
    }

    StaticJsonDocument<1536> docInput;
    DeserializationError error = deserializeJson(docInput, line);
    if (error) {
      Serial.println("Invalid JSON");
      return;
    }
    doc = docInput;
    File file = LittleFS.open("/config.json", "w");
    if (!file) {
      msg = "Failed to create file";
      return;
    }
    if (serializeJson(doc, file) == 0) {
      msg = "Failed to write to file";
    }
    file.close();
    Serial.println("Configuration updated, restarting...");
    analogWrite(PIN_HEATER, 0);
    ESP.restart();
  }
}

void listFiles() {
  Serial.println("------ FILES IN LITTLEFS ------");
  File root = LittleFS.open("/", "r");
  File file = root.openNextFile();
  while (file) {
    Serial.print("  ");
    Serial.print(file.name());
    Serial.print("  -  ");
    Serial.print(file.size());
    Serial.println(" bytes");
    file = root.openNextFile();
  }
  Serial.println("--------------------------------");
}

void initConf() {
  // The web UI scans downloaded .bin files for this marker before flashing
  // them, so it must stay in the image: --gc-sections drops it unless the
  // sketch references it. This boot line is that reference.
  Serial.println(FPSTR(PCB_MAGIC));

#if defined(ESP8266)
  if (!LittleFS.begin()) {
    Serial.println("Error mounting the file system. Formating...");
    LittleFS.format();
    if (!LittleFS.begin()) {
      Serial.println("[ERROR] Error mounting the file system after format");
      return;
    }
  }
#elif defined(ESP32)
  if (!LittleFS.begin(true)) {
    Serial.println("[Error mounting the file system");
    return;
  }
#endif

  loadConfiguration();

  if (pcbVer == 0) {
    Serial.print("[INFO] First boot: locking PCB version to ");
    Serial.println(PCB);
    pcbVer = PCB;
    doc["pcbVer"] = pcbVer;
    saveConfiguration(false);
  } else if (pcbVer == 1503) {
    // 1503 was only ever a 1502 board with a 1:50 gearbox preset; that flavour
    // no longer exists. Roll the registry back so updates keep resolving.
    Serial.println("[INFO] PCB 1503 folded into 1502");
    pcbVer = 1502;
    doc["pcbVer"] = pcbVer;
    saveConfiguration(false);
  }
  //listFiles();
  Serial.println();
  Serial.println("Type 'conf' to dump config or send a JSON config");
}
