# Pico W + DFRobot AI10 Face Recognition (Pico Display)

This project runs **face recognition** on a **Raspberry Pi Pico W** using the **DFRobot SEN0677 (AI10)** module, with a **Pico Display Pack (ST7789 240×135)** for local feedback.  
It is designed to run **stand-alone** (USB power only) and remains responsive even when no computer is attached.

---

## Hardware

- **Raspberry Pi Pico W**
- **DFRobot SEN0677 (AI10)** face recognition module  
- **Pico Display Pack** (ST7789, 240×135)
- Stable **5 V supply** for the AI10 (recommended)

### Connections

**AI10 → Pico W**
- TX → GP1  
- RX → GP0  
- GND → GND  
- VCC → external 5 V (shared GND)

**Pico Display Pack**
- Uses the standard Pimoroni pinout (SPI + GP14/15 buttons)

---

## Features

- Face **enrolment** via hardware button  
- Continuous **face recognition** with:
  - Hysteresis (no flicker between “RECO” / “No match”)
  - Fast drop to “No match” when the camera is covered
- Works with or without a USB serial console
- Non-blocking startup (safe on USB power banks)

---

## Controls

- **Button Y**: Enrol a new face  
- **Button X**: Clear / force “No match”

---

## Display States

- **READY** – system initialised  
- **RECO FACE** – recognised user (held stable while face remains present)  
- **No match** – no recognised face detected  
- **ENROL / ENROL OK / ENROL FAIL** – enrolment feedback

---

## Software Notes

- Display initialisation uses:
  ```cpp
  tft.init(135, 240);
  tft.setRotation(2);
