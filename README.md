# Acquirer FunOS

ESP32-S3 N16R8 game launcher for a 2.8-inch ST7789 display, XPT2046 touch, microSD and four physical buttons.

## Games
- Snake
- Breakout
- Flappy
- Bubble Pop (45-second score challenge)

## Confirmed wiring
| Signal | GPIO |
|---|---:|
| SPI SCK / MOSI / MISO | 12 / 11 / 13 |
| ST7789 CS / DC / RST | 14 / 8 / 6 |
| Backlight PWM | 15 |
| XPT2046 CS / IRQ | 10 / 5 |
| SD CS | 9 |
| LEFT / RIGHT / SELECT / BACK | 1 / 2 / 21 / 47 |
| Passive buzzer | 7 |

Buttons are active-low and wired to GND. TFT, touch and SD share SPI.

## Build
GitHub Actions builds on every push to `main`. Open the repository's **Actions** tab, select the latest successful **Build Acquirer FunOS** run, then download the artifact named **Acquirer-FunOS-ESP32S3**. The ZIP contains exactly one merged flash image: `Acquirer-FunOS-ESP32S3.bin`.

Flash the merged image at address `0x0` with a 16 MB flash size. This is a full flash image, not the application-only firmware binary.

Touch calibration uses the previously captured 9-point raw range (X: 299–3782, Y: 214–3793) and landscape rotation mapping. If the panel/controller orientation differs, adjust the mapping in `readInput()`.
