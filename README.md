# Control multi‑salida con Arduino Mega + ESP‑01 + Blynk

## 📌 Descripción

Sistema domótico escalable basado en **Arduino Mega 2560** y **ESP‑01** (firmware AT) que permite:

- Control remoto mediante **Blynk** (app o web).
- Control local mediante **botones físicos** (siempre funcionales, incluso sin Internet).
- Gestión de **actuadores** (LEDs, relé, PWM) y **entradas** (botones, sensores) mediante tablas de configuración.

La arquitectura está diseñada para ser **fácilmente ampliable**: añadir un nuevo actuador o una nueva entrada requiere solo una línea en la tabla correspondiente.

---

## 🧰 Hardware necesario

| Componente           | Conexión / Notas |
|----------------------|------------------|
| Arduino Mega 2560    | Placa principal |
| ESP‑01               | WiFi, firmware AT, 115200 baudios |
| LED (pin 13)         | Ánodo → pin 13, cátodo → GND (con resistencia) |
| LED (pin 12)         | Igual que el anterior |
| LED PWM (pin 3)      | Con resistencia, para dimmer |
| Relé (pin 4)         | Módulo relé (activo LOW o HIGH según el módulo) |
| Botones (pines 8,9)  | Un terminal al pin, otro a GND (usamos INPUT_PULLUP) |
| Botón rele (pin 10)  | Igual que los anteriores |
| Botones PWM (pines 6 y 7) | Subir / bajar brillo |

> **ESP‑01**: alimentar con pin 3.3V del Mega (o regulador externo).  
> **Conexión serie**:  
> - ESP TX → Mega pin 19 (RX1)  
> - ESP RX → Mega pin 18 (TX1) con **divisor de tensión** (1kΩ y 2.2kΩ).

---

## 📚 Librerías necesarias

- `BlynkSimpleShieldEsp8266.h` (oficial de Blynk)
- `ESP8266_Lib.h`
- `WiFiEsp.h` (incluida automáticamente)

Instala la librería **Blynk** desde el gestor de librerías del IDE de Arduino.

---

## 🔐 Credenciales (archivo `secrets.h`)

Crea un archivo `secrets.h` en la misma carpeta del sketch:

```cpp
#ifndef SECRETS_H
#define SECRETS_H

#define BLYNK_TEMPLATE_ID   "TU_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "MegaRemote"
#define BLYNK_AUTH_TOKEN    "TU_AUTH_TOKEN"

const char* WIFI_SSID     = "nombre_de_tu_wifi";
const char* WIFI_PASSWORD = "tu_contraseña";

#endif