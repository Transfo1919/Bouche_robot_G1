# Bouche animée G1 — ESP32 + OLED

<p align="center">
  <img src="img/Smile.jpg" alt="Bouche animée en fonctionnement" width="45%">
</p>

Module d'expressivité visuelle pour le Unitree G1 : une bouche animée sur écran OLED, pilotée par un ESP32 en liaison série avec le Jetson du robot, synchronisée avec le pipeline GPT/TTS existant (`g1_agent_interim`).

## 🧰 Matériel nécessaire

> ⚠️ Ce projet nécessite impérativement :
> - **1 ESP32** (WROOM-32)
> - **1 écran OLED SH1106** 1.3" I2C, 128×64 px
> - Un câble USB **de données** (pas "charge only")

## 📁 Structure du repo

```
Bouche_G1_ESP32/
├── README.md
├── esp32/              → Projet PlatformIO (flashé sur l'ESP32)
│   ├── platformio.ini
│   └── src/
│       └── main.cpp
├── jetson/              → Tourne sur le Jetson du robot
│   └── launch.py
│
└── img
     ├── cablage.png
     └── smile.jpg

```

**`esp32/platformio.ini`** :
```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
monitor_port = /dev/ttyUSB0
upload_port = /dev/ttyUSB0
lib_deps =
    olikraus/U8g2
    bblanchon/ArduinoJson
```
(`WiFi.h` et `WebServer.h` sont natifs au framework ESP32 Arduino, pas besoin de les lister.)

## 🎯 Objectif

Donner au G1 une expressivité visuelle simple et lisible de loin : la bouche change de forme selon ce que le robot dit ou ressent (neutre au repos, animée quand il parle, expressions selon l'émotion détectée par GPT).



## 🛠️ Hardware

| Composant | Détail |
|---|---|
| Microcontrôleur | ESP32 WROOM-32 |
| Écran | OLED **SH1106** 1.3" I2C, 128×64 — *attention : pas un SSD1306, mauvaise identification initiale source de bugs* |
| Librairie écran | U8g2 (olikraus/U8g2) |
| Connexion Jetson ↔ ESP32 | USB-C, port série `/dev/esp32` |
| Identifiant USB | CP210x (VID `10c4`, PID `ea60`) |

### Câblage

<p align="center">
  <img src="img/cablage.png" alt="Bouche animée en fonctionnement" width="65%">
</p>



```
ESP32 WROOM-32          OLED SH1106 1.3"
─────────────────       ─────────────────
GPIO21          ───────  SDA
GPIO22          ───────  SCL (parfois marqué SCK)
3.3V            ───────  VDD (= VCC)
GND             ───────  GND
```
Adresse I2C confirmée par scan : **0x3C**

### Règle udev (pour avoir `/dev/esp32` stable, quel que soit le port USB)

```bash
echo 'SUBSYSTEM=="tty", ATTRS{idVendor}=="10c4", ATTRS{idProduct}=="ea60", SYMLINK+="esp32"' | sudo tee /etc/udev/rules.d/99-esp32.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## 🏗️ Architecture logicielle

```
Téléphone/PC (WiFi bureau 192.168.0.x)
      │
      ▼ http://192.168.0.128:8888
dashboard.py  ←── seul programme à ouvrir /dev/esp32
      │
      ├── Port série /dev/esp32 (USB-C) → ESP32
      │     └── OLED SH1106 1.3" (bouche animée)
      │
      ├── Socket TCP 127.0.0.1:9876 ← reçoit émotions de main.py
      │
      └── subprocess → lance/arrête main.py, modes robot, vision

main.py
      └── agent/parler_client.py → socket 9876 → dashboard.py → ESP32
```

> **Règle importante** : un seul programme (`dashboard.py`) doit avoir la main sur `/dev/esp32` — sinon conflit d'accès au port série.

## 🗣️ Expressions disponibles

| Expression | Déclenchement | Statut |
|---|---|---|
| `content` | Sourire plein — état par défaut | ✅ Implémenté |
| `surpris` | Ovale creux avec relief | ✅ Implémenté |
| `parle` | Lèvre inférieure animée en sinusoïde — pendant que le TTS parle | ✅ Implémenté |
| `colere`, `muet`, `neutre` | Envisagées dans les discussions initiales | ❌ Pas encore codées dans `main.cpp` — toute valeur non reconnue efface juste l'écran |

## 📡 Protocole de communication

**Série, Jetson → ESP32 :**
```json
{"cmd": "emotion", "value": "parle"}
{"cmd": "emotion", "value": "content"}
```

## Aller plus loin

**Synchronisation avec GPT** (dans `agent/events.py`) :
- `send_emotion("parle")` → déclenché sur `response.output_audio.delta` (début de la parole)
- `send_emotion("content")` → déclenché après `play_audio`, sur `response.output_audio.done` (fin de la parole)

## 🖥️ Dashboard web

**Accès** : `http://192.168.0.128:8888`

**4 onglets :**
- **Tâches** — logs filtrables, stats de session, boutons lancer/arrêter
- **Robot** — modes Damping / Seating / Standing / Regular + contrôle manuel de la bouche
- **Capteurs** — hardware détecté (micro, caméras, ESP32) + modules IA (face_id, vision, feu, chute, QR)
- **Conversations** — historique Toi/G1 horodaté

**Routes API :**
```
GET /api/run?script=main       → lancer main.py
GET /api/stop?script=main      → arrêter main.py
GET /api/status                → statut des programmes
GET /api/emotion?value=parle   → changer l'expression de la bouche
GET /api/stats                 → stats de session
GET /api/capteurs              → état des capteurs hardware
WS  /ws/logs                   → logs temps réel (WebSocket)
```

**Commandes utiles (kill/relance) :**
```bash
sudo kill -9 $(pgrep -f dashboard.py) 2>/dev/null
sudo fuser -k 8888/tcp 9876/tcp 2>/dev/null
sleep 2
cd /home/unitree/g1_agent_interim && python3.8 dashboard.py
```

## ⚠️ Difficultés & solutions rencontrées

### Écran identifié à tort comme SSD1306

- **Problème** : librairie et adressage incorrects, écran ne s'allumait pas / affichait n'importe quoi
- **Cause** : le modèle réel de l'écran est un **SH1106**, visuellement identique au SSD1306 mais avec un contrôleur différent
- **Solution** : scan I2C pour confirmer l'adresse (`0x3C`), puis utilisation de la librairie **U8g2** (gère SH1106 correctement, contrairement à Adafruit_SSD1306)
- **Statut** : résolu

### Compilation ESP32 impossible sur le Jetson (ARM64)

- **Problème** : PlatformIO/Arduino IDE plantent à la compilation sur le Jetson
- **Cause** : les toolchains ESP32 ne sont pas disponibles pour ARM64
- **Solution** : compiler le firmware `.bin` sur un PC classique (x86), puis le transférer et le flasher depuis le robot avec `esptool.py` :
  ```bash
  # Sur le PC, après build PlatformIO
  scp .pio/build/esp32dev/firmware.bin unitree@192.168.0.128:/home/unitree/esp32_firmware.bin

  # Sur le robot
  sudo kill $(lsof -t /dev/ttyUSB0)   # libérer le port
  ~/.platformio/packages/tool-esptoolpy/esptool.py \
    --chip esp32 --port /dev/ttyUSB0 --baud 460800 \
    write_flash -z 0x10000 /home/unitree/esp32_firmware.bin
  ```
- **Statut** : résolu

### Câble USB "charge only"

- **Problème** : échecs d'upload aléatoires (`chip stopped responding`)
- **Cause** : certains câbles USB ne transportent que l'alimentation, pas les données
- **Solution** : vérifier que le câble utilisé est bien un câble de données
- **Statut** : résolu

## ➡️ Reste à faire

1. Brancher l'ESP32 en USB-C sur le port libre du Jetson en configuration définitive
2. Finaliser l'intégration de `send_emotion()` dans `agent/events.py`
3. Ajouter le bouton "Flash ESP32" dans le dashboard pour automatiser le workflow de mise à jour firmware
4. Étendre l'affichage OLED à d'autres contenus (nom de la personne reconnue, sous-titres, heure/date) selon le contexte
