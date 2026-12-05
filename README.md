# HairClip 🎀

A wearable hair clip display built on the LilyGO T-Display (ESP32, 1.14" ST7789V screen). Change the text, colors and emojis live from your phone over Bluetooth Low Energy using the free nRF Connect app. No custom app needed.

## Features
- **Live text over BLE.** Write a message from your phone and the screen updates instantly.
- **Cursive font.** Uses Italianno (SIL Open Font License) if `Italianno32.h` is present, otherwise falls back to the built-in pixel font.
- **Auto scrolling.** Short messages sit centered. Long ones scroll smoothly.
- **Color modes.** Background and text color themes, including TikTok-style "pinkfont" and "yellowfont".
- **Pixel emojis.** Real UTF-8 emojis and text shortcodes are drawn as 8×8 pixel art.
- **Remembers everything.** Text and mode are saved to flash and restored on power-up.
- **Battery friendly.** 80 MHz CPU, 50% PWM backlight, screen sleep button, and redraws only when needed.

## Hardware
- LilyGO T-Display (original ESP32, 1.14" 135×240 ST7789V, CH9102F USB)
- 3.7V LiPo battery (JST 1.25mm, **check polarity before plugging in**)
- A hair clip and glue or a case

## Usage
1. Flash the firmware (PlatformIO).
2. Open **nRF Connect** on your phone and connect to **HairClip**.
3. Open the custom service, tap the write arrow on the characteristic, set the format to **Text / UTF-8**, and send a message.

Examples:
```
pinkfont i love being a woman <3
yellowfont miss u
dark hello *star*
blue
```
A message can start with a mode name. Sending only a mode name changes the color and keeps the current text. Reading the characteristic returns the current mode and text.

### Modes
`dark` (default), `pink`, `blue`, `green`, `purple`, `yellow`, `orange`, `white`, `pinkfont`, `yellowfont`

### Emoji shortcodes
For phone apps that can't send emojis
