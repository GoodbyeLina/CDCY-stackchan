# Stack-chan å›ºä»¶ç¼–è¯‘é—®é¢˜æ±‡æ€»ä¸è®°å½•

> è®°å½• `firmware/` ç›®å½•ä¸‹ ESP-IDF ç¼–è¯‘è¿‡ç¨‹ä¸­é‡åˆ°çš„é—®é¢˜ã€æ ¹å› ã€è§£å†³æ–¹æ¡ˆï¼Œä»¥åŠåç»­å¯èƒ½å¯¹ä»£ç çš„æ”¹åŠ¨ã€‚
> ç»´æŠ¤äººï¼šé¡¹ç›®ç»´æŠ¤è€… / ä½ è‡ªå·±
> æœ€åæ›´æ–°ï¼š2026-07-14

---

## 1. é¡¹ç›®åŸºç¡€ä¿¡æ¯

| é¡¹ç›® | è¯´æ˜ |
|------|------|
| æ„å»ºç³»ç»Ÿ | ESP-IDF v5.5.4 |
| ç›®æ ‡èŠ¯ç‰‡ | ESP32-S3 |
| é»˜è®¤æ¿å‹ | `CONFIG_BOARD_TYPE_M5STACK_STACK_CHAN=y` |
| Python | 3.10+ |
| å·¥ç¨‹å…¥å£ | `firmware/CMakeLists.txt` |
| ä¸»è¦ä¾èµ– | `xiaozhi-esp32` (å½“å‰ `repos.json` é”å®š `v2.2.4`) |

### å¸¸ç”¨å‘½ä»¤

```bash
# æ‹‰å–/æ›´æ–°ä¾èµ–ï¼ˆxiaozhi-esp32ã€mooncake ç­‰ï¼‰
python ./fetch_repos.py

# è®¾ç½®ç›®æ ‡èŠ¯ç‰‡ï¼ˆå¿…é¡»åœ¨é¦–æ¬¡æ„å»ºæˆ–åˆ‡æ¢èŠ¯ç‰‡åæ‰§è¡Œï¼‰
idf.py set-target esp32s3

# æ¸…ç†æ„å»ºç›®å½•
idf.py fullclean

# ç¼–è¯‘
idf.py build

# çƒ§å½• + ä¸²å£ç›‘è§†
idf.py flash
idf.py monitor
```

---

## 2. å…³é”® sdkconfig é…ç½®ï¼ˆM5Stack Stack-chanï¼‰

ä»¥ä¸‹é…ç½®å¿…é¡»æ­£ç¡®ï¼Œå¦åˆ™ç¼–è¯‘æˆ–è¿è¡Œä¼šå‡ºé—®é¢˜ï¼š

| é…ç½®é¡¹ | æ¨èå€¼ | è¯´æ˜ |
|--------|--------|------|
| `CONFIG_IDF_TARGET` | `esp32s3` | ç›®æ ‡èŠ¯ç‰‡ |
| `CONFIG_BOARD_TYPE_M5STACK_STACK_CHAN` | `y` | æ¿å‹ |
| PSRAM | å¼€å¯ | èœå• `Component config -> ESP PSRAM` |
| Flash SPI speed | 80 MHz | èœå• `Serial Flasher config` |
| SPI RAM mode | Quad Mode PSRAM | èœå• `Component config -> ESP PSRAM` |

### ä¿®æ”¹æ–¹å¼

```bash
idf.py menuconfig
# æˆ–ç›´æ¥åœ¨ firmware/sdkconfig é‡Œä¿®æ”¹åé‡æ–°æ„å»º
```

---

## 3. é—®é¢˜è®°å½•

### Issue #1ï¼šI2S / LEDC / Video ç›¸å…³ API æŠ¥é”™

**å‘ç”Ÿæ—¶é—´**ï¼š2026-07-14

**æŠ¥é”™æ‘˜è¦**ï¼š

```text
error: 'i2s_std_slot_config_t' has no non-static data member named 'left_align'
error: 'i2s_std_clk_config_t' has no non-static data member named 'ext_clk_freq_hz'
error: 'i2s_tdm_config_t' was not declared in this scope
error: 'ledc_fade_stop' was not declared in this scope
error: 'V4L2_PIX_FMT_RGB565' was not declared in this scope
error: 'image_to_jpeg_cb' was not declared in this scope
```

**æ¶‰åŠæ–‡ä»¶**ï¼š

- `firmware/xiaozhi-esp32/main/audio/codecs/es8389_audio_codec.cc`
- `firmware/xiaozhi-esp32/main/audio/codecs/box_audio_codec.cc`
- `firmware/xiaozhi-esp32/main/audio/codecs/es8388_audio_codec.cc`
- `firmware/xiaozhi-esp32/main/led/gpio_led.cc`
- `firmware/xiaozhi-esp32/main/display/lvgl_display/lvgl_display.cc`

**æ ¹å› **ï¼š

ç›®æ ‡èŠ¯ç‰‡è¢«é”™è¯¯åœ°è®¾ç½®æˆäº† `esp32`ï¼Œè€Œä¸æ˜¯é¡¹ç›®è¦æ±‚çš„ `esp32s3`ã€‚`build/project_description.json` é‡Œæ˜¾ç¤º `target: esp32`ï¼Œå¯¼è‡´ sdkconfig ç”Ÿæˆçš„æ˜¯ ESP32 é…ç½®ï¼Œè€Œ `xiaozhi-esp32` çš„ä»£ç è·¯å¾„æœŸæœ›çš„æ˜¯ ESP32-S3ï¼Œè¿›è€Œè§¦å‘ä¸€ç³»åˆ— API/å¤´æ–‡ä»¶ä¸åŒ¹é…ã€‚

**è§£å†³æ–¹æ³•**ï¼š

```bash
idf.py set-target esp32s3
idf.py menuconfig
# ç¡®è®¤å¹¶è®¾ç½®ï¼š
#   - PSRAMï¼šå¼€å¯
#   - Flash SPI speedï¼š80 MHz
#   - SPI RAM modeï¼šQuad Mode PSRAM
idf.py fullclean
idf.py build
```

**çŠ¶æ€**ï¼šå·²è§£å†³

---

## 4. å·²çŸ¥æ˜“è¸©å‘ç‚¹

1. **åˆ‡æ¢èŠ¯ç‰‡åå¿…é¡» `set-target`**
   - ä¸è¦ä»¥ä¸º `sdkconfig.defaults` å†™äº† `CONFIG_IDF_TARGET="esp32s3"` å°±å¤Ÿäº†ï¼Œæ‰§è¡Œ `idf.py set-target esp32s3` ä¼šé‡æ–°ç”Ÿæˆ `sdkconfig` å¹¶è§¦å‘å®Œæ•´ reconfigureã€‚

2. **åˆ‡æ¢ç›®æ ‡åå»ºè®® `fullclean`**
   - æ—§ `build/` ç›®å½•é‡Œå¯èƒ½æ®‹ç•™æ—§èŠ¯ç‰‡çš„ object æ–‡ä»¶å’Œ `project_description.json`ï¼Œä¼šå¯¼è‡´å¥‡æ€ªæŠ¥é”™ã€‚

3. **ä¾èµ–ç¼ºå¤±æ—¶è¿è¡Œ `fetch_repos.py`**
   - å¦‚æœ `components/` æˆ– `xiaozhi-esp32/` ç›®å½•ç¼ºå¤±/ä¸ºç©ºï¼Œè¿è¡Œ `python ./fetch_repos.py` é‡æ–°æ‹‰å–ã€‚

4. **patch æ–‡ä»¶ç‰ˆæœ¬ç»‘å®š**
   - `firmware/patches/xiaozhi-esp32.patch` æ˜¯é’ˆå¯¹ `xiaozhi-esp32 v2.2.4` çš„ã€‚å¦‚æœåç»­å‡çº§ `xiaozhi-esp32` åˆ° `v2.2.6` æˆ–æ›´é«˜ç‰ˆæœ¬ï¼Œéœ€é‡æ–°æ£€æŸ¥è¯¥ patch æ˜¯å¦è¿˜èƒ½å¹²å‡€åº”ç”¨ã€‚

5. **ESP-IDF ç‰ˆæœ¬ä¸ xiaozhi-esp32 ç‰ˆæœ¬å…¼å®¹æ€§**
   - å½“å‰ç¯å¢ƒä½¿ç”¨ ESP-IDF v5.5.4ã€‚
   - `xiaozhi-esp32` çš„ `main/idf_component.yml` å£°æ˜ `idf >= 5.5.2`ã€‚
   - å¦‚æœåç»­åˆé‡åˆ°ç±»ä¼¼ API ä¸å…¼å®¹æŠ¥é”™ï¼Œåº”é¦–å…ˆç¡®è®¤ `set-target` æ˜¯å¦æ­£ç¡®ï¼Œå…¶æ¬¡å†è€ƒè™‘æ˜¯å¦ `xiaozhi-esp32` ç‰ˆæœ¬ä¸ ESP-IDF ç‰ˆæœ¬ä¸åŒ¹é…ã€‚

6. **Component Manager ä¾èµ–ä¸‹è½½å¤±è´¥**
   - `managed_components/` ä¸­çš„ç»„ä»¶ç”± ESP-IDF Component Manager è‡ªåŠ¨ä¸‹è½½ã€‚å¦‚æœæ„å»ºæ—¶å¡ä½æˆ–æŠ¥é”™ï¼Œæ£€æŸ¥ç½‘ç»œè¿æ¥ï¼Œæˆ–æ‰‹åŠ¨æ‰§è¡Œ `idf.py reconfigure` è§¦å‘ä¸‹è½½ã€‚

---

## 5. ä»£ç æ”¹åŠ¨è®°å½•

| æ—¥æœŸ | æ–‡ä»¶ | æ”¹åŠ¨è¯´æ˜ | æ”¹åŠ¨äºº | çŠ¶æ€ |
|------|------|----------|--------|------|
| â€” | â€” | â€” | â€” | â€” |

> æ³¨ï¼šå½“å‰å°šæœªå¯¹æºç è¿›è¡Œä»»ä½•æ”¹åŠ¨ã€‚åç»­æ¯æ¬¡å¯¹ `firmware/xiaozhi-esp32` æˆ– `firmware/` ä¸‹æ–‡ä»¶åšä¿®æ”¹æ—¶ï¼Œéƒ½åº”åœ¨æ­¤è®°å½•ã€‚

---

## 6. å‚è€ƒæ–‡ä»¶

- `firmware/README.md` â€” æ„å»ºè¯´æ˜
- `firmware/fetch_repos.py` â€” ä¾èµ–æ‹‰å–è„šæœ¬
- `firmware/repos.json` â€” ä¾èµ–ç‰ˆæœ¬é”å®š
- `firmware/patches/xiaozhi-esp32.patch` â€” å¯¹ xiaozhi-esp32 çš„å®šåˆ¶ patch
- `firmware/sdkconfig.defaults` â€” é»˜è®¤ sdkconfig
- `firmware/.vscode/settings.json` â€” VSCode ESP-IDF æ’ä»¶é…ç½®


## 7. ĞÔÄÜÎÊÌâ¼ÇÂ¼£¨2026-07-14£©

### Issue #2£ºÆÁÄ»¿¨¶Ù¡¢´¥ÃşÑÓ³Ù¸ß

**·¢ÉúÊ±¼ä**£º2026-07-14

**ÏÖÏó**£º
- ÆÁÄ»Ë¢ĞÂ·Ç³£¿¨¶Ù
- ´¥ÃşÆÁÏìÓ¦ÑÓ³Ù¸ß

**¸ùÒò·ÖÎö**£º

1. **LVGL ÈÎÎñÓÅÏÈ¼¶Ì«µÍ**
   - ÎÄ¼ş£ºirmware/xiaozhi-esp32/main/display/lcd_display.cc`n   - ´úÂë£ºport_cfg.task_priority = 1;`n   - FreeRTOS ¿ÕÏĞÈÎÎñÓÅÏÈ¼¶Îª 0£¬LVGL Ö»¸ß 1 ¼¶¡£ÒôÆµ¡¢ÍøÂç¡¢Ğ­ÒéµÈÈÎÎñ»áÆµ·±ÇÀÕ¼ LVGL£¬µ¼ÖÂË¢ĞÂºÍ´¥ÃşÏìÓ¦¶¼±äÂı¡£

2. **LVGL ÏÔÊ¾»º³åÇøÌ«Ğ¡**
   - ÎÄ¼ş£ºirmware/xiaozhi-esp32/main/display/lcd_display.cc`n   - ´úÂë£º.buffer_size = static_cast<uint32_t>(width_ * 20)`n   - 320x240 µÄÆÁÄ»Ö»·ÖÅä 20 ĞĞ£¨Ô¼ 12.8KB£©£¬LVGL ĞèÒª·ÖÔ¼ 12 ´Î²ÅÄÜË¢ĞÂÍêÕûÒ»ÆÁ£¬¿ªÏúºÜ´ó¡£

3. **LCD SPI Ê±ÖÓÖ»ÓĞ 40MHz**
   - ÎÄ¼ş£ºirmware/xiaozhi-esp32/main/boards/m5stack-core-s3/m5stack_core_s3.cc`n   - ´úÂë£ºio_config.pclk_hz = 40 * 1000 * 1000;`n   - ËäÈ» Flash SPI ÒÑÅäÖÃÎª 80MHz£¬µ« LCD µÄ SPI Ê±ÖÓÊÇÔ´ÂëÀïÓ²±àÂëµÄ 40MHz£¬Ã»ÓĞ¸Ä¡£

4. **µ¥»º³å£¬Ã»ÓĞË«»º³å**
   - ÎÄ¼ş£ºirmware/xiaozhi-esp32/main/display/lcd_display.cc`n   - ´úÂë£º.double_buffer = false`n   - µ¥»º³å»áÔÚ flush Ê±×èÈû»æÖÆ¡£

5. **´¥ÃşÂÖÑ¯ 50Hz**
   - ÎÄ¼ş£ºirmware/xiaozhi-esp32/main/boards/m5stack-core-s3/m5stack_core_s3.cc`n   - ´úÂë£ºesp_timer_start_periodic(touchpad_timer_, 20 * 1000);`n   - 20ms ÂÖÑ¯Ò»´Î£¬²»ËãºÜÂı£¬µ«ºÍ I2C ×ÜÏß¹²Ïí¡¢LVGL µÍÓÅÏÈ¼¶µş¼Óºó£¬ÑÓ³Ù¸ĞÃ÷ÏÔ¡£

6. **I2C ×ÜÏßÄ¬ÈÏ 100kHz**
   - ÎÄ¼ş£ºirmware/xiaozhi-esp32/main/boards/m5stack-core-s3/m5stack_core_s3.cc`n   - InitializeI2c() ÖĞÃ»ÓĞÉèÖÃ I2C Ê±ÖÓÆµÂÊ£¬Ä¬ÈÏ 100kHz¡£
   - ÕâÌõ×ÜÏßÍ¬Ê±¹Ò×Å AXP2101£¨PMIC£©¡¢AW9523£¨IO À©Õ¹£©¡¢FT6336£¨´¥Ãş£©£¬Í¨ĞÅ»á»¥ÏàÓ°Ïì¡£

7. **°åĞÍÑ¡Ôñ¿ÉÄÜ´æÔÚ²»Æ¥Åä**
   - µ±Ç° sdkconfig ÖĞ CONFIG_BOARD_TYPE_M5STACK_STACK_CHAN=y`n   - µ« xiaozhi-esp32 µÄ main/Kconfig.projbuild ºÍ main/CMakeLists.txt ÖĞÃ»ÓĞÕâ¸ö°åĞÍ£¬Ö»ÓĞ M5STACK_CORE_S3 µÈ¡£
   - ĞèÒªÈ·ÈÏÊµ¼ÊÔËĞĞµÄ°åĞÍ´úÂëÊÇ·ñÎª m5stack-core-s3¡£

**½¨ÒéµÄÓÅ»¯·½Ïò**£º
- Ìá¸ß port_cfg.task_priority£¨Èç 5~10£©
- Ôö´ó .buffer_size£¨Èç width_ * 40 »ò¸ü´ó£©
- Ìá¸ß LCD SPI Ê±ÖÓµ½ 60~80MHz
- ¿ªÆôË«»º³å£¨Èç¹ûÄÚ´æÔÊĞí£©
- Ëõ¶Ì´¥ÃşÂÖÑ¯ÖÜÆÚµ½ 10ms
- ½« I2C ×ÜÏßÆµÂÊÌá¸ßµ½ 400kHz

**×´Ì¬**£º´ıÓÅ»¯

