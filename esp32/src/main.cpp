#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, 22, 21);

const char* AP_SSID = "G1-Robot";
const char* AP_PASSWORD = "";

WebServer server(80);

#define NB_LIGNES 6
#define LONG_LIGNE 24
String logs[NB_LIGNES];
int logIndex = 0;

String modeActuel = "content";
float parleOpen = 0.0;
bool parleDir = true;

void afficherLogs();

void ajouterLog(String msg) {
  if (msg.length() > LONG_LIGNE) msg = msg.substring(0, LONG_LIGNE);
  logs[logIndex] = msg;
  logIndex = (logIndex + 1) % NB_LIGNES;
  afficherLogs();
}

void afficherLogs() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_5x7_tr);
  for (int i = 0; i < NB_LIGNES; i++) {
    int idx = (logIndex + i) % NB_LIGNES;
    u8g2.drawStr(0, 9 + i * 9, logs[idx].c_str());
  }
  u8g2.sendBuffer();
}

// ───────────── Dessin bouche ─────────────

void dessiner(String emotion) {
  u8g2.clearBuffer();

  if (emotion == "content") {
    for (int x = 18; x <= 110; x++) {
      float prog = (float)(x - 18) / (110 - 18);
      float yBas  = 20 + 32 * 4 * prog * (1 - prog);
      float yHaut = 20 + 12 * 4 * prog * (1 - prog);
      for (int y = (int)yHaut; y <= (int)yBas; y++) {
        u8g2.drawPixel(x, y);
      }
    }

  } else if (emotion == "surpris") {
    for (int x = 26; x <= 102; x++) {
      float dx = (x - 64) / 38.0;
      float inside = 1 - dx * dx;
      if (inside < 0) inside = 0;
      float dy_max = 19 * sqrt(inside);
      for (int y = (int)(32 - dy_max); y <= (int)(32 + dy_max); y++) {
        u8g2.drawPixel(x, y);
      }
    }
    u8g2.setDrawColor(0);
    for (int x = 34; x <= 94; x++) {
      float dx = (x - 64) / 30.0;
      float inside = 1 - dx * dx;
      if (inside < 0) inside = 0;
      float dy_max = 12 * sqrt(inside);
      for (int y = (int)(33 - dy_max); y <= (int)(33 + dy_max); y++) {
        u8g2.drawPixel(x, y);
      }
    }
    u8g2.setDrawColor(1);
  }

  u8g2.sendBuffer();
}




void dessinerParle() {
  u8g2.clearBuffer();

  for (int x = 18; x <= 110; x++) {
    float prog = (float)(x - 18) / (110 - 18);

    // Lèvre supérieure fixe (même courbe que content)
    float yHaut = 20 + 12 * 4 * prog * (1 - prog);

    // Lèvre inférieure mobile
    float yBas = yHaut + parleOpen * 28 * sin(prog * 3.14159);

    for (int y = (int)yHaut; y <= (int)yBas; y++) {
      u8g2.drawPixel(x, y);
    }
  }

  // Animation ouverture/fermeture
  parleOpen += parleDir ? 0.15 : -0.15;
  if (parleOpen >= 0.7) parleDir = false;
  if (parleOpen <= 0.0) parleDir = true;

  u8g2.sendBuffer();
}

void changerMode(String nouveauMode) {
  modeActuel = nouveauMode;
  parleOpen = 0.0;
  parleDir = true;
  if (modeActuel != "parle") dessiner(modeActuel);
}

// ───────────── Page web ─────────────

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>G1 - Controle</title>
<style>
  body { font-family: sans-serif; background: #111; color: #fff;
         display: flex; flex-direction: column; align-items: center;
         padding: 24px; gap: 10px; margin: 0; }
  h2 { margin: 16px 0 4px; font-size: 18px; color: #aaa; }
  button { width: 200px; padding: 14px; border-radius: 12px;
           border: none; font-size: 15px; cursor: pointer;
           background: #222; color: #fff; }
  button:active { background: #1a6fff; }
  .stop { background: #441111; }
  .stop:active { background: #aa2222; }
  .warn { background: #443300; }
  #status { font-size: 12px; color: #555; margin-top: 12px;
            white-space: pre-wrap; text-align: center; }
</style>
</head>
<body>

<h2>Programmes</h2>
<button onclick="run('main')">Lancer main.py</button>
<button class="stop" onclick="stopScript('main')">Stop main.py</button>
<button onclick="checkStatus()">Verifier statut</button>

<h2>Modes robot</h2>
<button onclick="run('damping')">Damping</button>
<button onclick="run('seating')">Seating</button>
<button onclick="run('standing')">Locked Standing</button>
<button class="warn" onclick="run('regular')">Regular ⚠️</button>

<h2>Bouche</h2>
<button onclick="emotion('content')">Sourire</button>
<button onclick="emotion('surpris')">Surpris</button>
<button onclick="emotion('parle')">Parle</button>

<p id="status">Connecte au G1</p>

<script>
async function run(s) {
  const r = await fetch('/run?script=' + s);
  document.getElementById('status').textContent = await r.text();
}
async function stopScript(s) {
  const r = await fetch('/stop?script=' + s);
  document.getElementById('status').textContent = await r.text();
}
async function checkStatus() {
  const r = await fetch('/checkstatus');
  document.getElementById('status').textContent = await r.text();
}
async function emotion(m) {
  await fetch('/set?mode=' + m);
  document.getElementById('status').textContent = 'Bouche : ' + m;
}
</script>
</body></html>
)rawliteral";

void handleRoot() { server.send(200, "text/html", PAGE); }

void handleSet() {
  if (server.hasArg("mode")) {
    changerMode(server.arg("mode"));
    server.send(200, "text/plain", "ok");
  }
}

void handleRun() {
  String script = server.hasArg("script") ? server.arg("script") : "";
  JsonDocument doc;
  doc["event"] = "run";
  doc["script"] = script;
  String out;
  serializeJson(doc, out);
  Serial.println(out);
  ajouterLog("> run " + script);
  server.send(200, "text/plain", "Commande envoyee : " + script);
}

void handleStop() {
  String script = server.hasArg("script") ? server.arg("script") : "";
  JsonDocument doc;
  doc["event"] = "stop";
  doc["script"] = script;
  String out;
  serializeJson(doc, out);
  Serial.println(out);
  ajouterLog("> stop " + script);
  server.send(200, "text/plain", "Stop : " + script);
}

void handleCheckStatus() {
  JsonDocument doc;
  doc["event"] = "status";
  String out;
  serializeJson(doc, out);
  Serial.println(out);
  ajouterLog("> status ?");
  server.send(200, "text/plain", "Demande envoyee, voir OLED");
}

// ───────────── UART (Jetson) ─────────────

void handleUART() {
  if (Serial.available()) {
    String ligne = Serial.readStringUntil('\n');
    ligne.trim();
    if (ligne.length() == 0) return;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, ligne);

    if (!err) {
      String cmd = doc["cmd"] | "";
      if (cmd == "emotion") {
        changerMode(doc["value"] | "content");
        return;
      }
      ajouterLog(ligne);
    } else {
      changerMode(ligne);
    }
  }
}

// ───────────── Setup ─────────────

void setup() {
  Serial.begin(115200);
  delay(500);

  Wire.begin(21, 22);
  Wire.setClock(100000);
  u8g2.begin();

  for (int i = 0; i < NB_LIGNES; i++) logs[i] = "";

  WiFi.softAP(AP_SSID, AP_PASSWORD);
  IPAddress ip = WiFi.softAPIP();

  ajouterLog("WiFi: G1-Robot");
  ajouterLog("IP: " + ip.toString());

  server.on("/",            handleRoot);
  server.on("/set",         handleSet);
  server.on("/run",         handleRun);
  server.on("/stop",        handleStop);
  server.on("/checkstatus", handleCheckStatus);
  server.begin();

  ajouterLog("Pret !");

  delay(3000);
  dessiner("content");
}

// ───────────── Loop ─────────────

void loop() {
  server.handleClient();
  handleUART();

  if (modeActuel == "parle") {
    dessinerParle();
    delay(20);
  } else {
    delay(30);
  }
}
