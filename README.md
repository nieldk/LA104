# LA104 Logic Analyser 

This is a firmware fork from the origional firmware.
Sadly this will require building in IAR so I will aim to upload releases fairly often.
I'm using IAR 4.6 locally.

## Features Added / Changed

* Speed up boot screen to minimal time
* Hold K3 and use the A wheel to adjust X pos
* Hold K3 and use the B wheel to adjust time base
* Hold K4 and use the B wheel to smart move the selected time menu item
* Press K4 with no menu entered to cycle which time menu item is selected
* New protocol decoders: CAN, USB, DMX512 and SWD, next to the original User, SPI, I2C and UART (see "Decoders")
* New test outputs: CAN, DMX, USB and SWD, next to the original PWM, SPI, I2C and UART (see "Outputs")
* Trigger presets per decoder (see "Trigger presets")
* Auto zoom: hold K3 and K4 to fit the capture to the screen, K1 and K2 to fit the decoded frames
* Save VCD (File menu, SaveVcd) for PulseView and GTKWave, and a sigrok session file (SaveSr) that PulseView opens directly
* Save decoded frames as CSV (File menu, SaveDec) and AutoSave after each capture (see "Saving")
* tools/dfuload.py: Python flasher for the DFU disk (port of gabonator's dfuload), see "Flashing"
* About screen (Setting menu, About) with author, donation link, hardware and build info
* Save and load setups as files on the USB disk (File menu, SaveSet / LoadSet)
* System info screen (Setting menu, SysInfo) with BIOS, LCD, FPGA, disk and MCU details
* New startup screen with the build date
* Startup logo is Inc/Logo.h, made from any image with tools/logo.py (needs Pillow): `python3 tools/logo.py image.png LA104_APP/LA104/Inc/Logo.h`



## Instructions

### Decoders

Select the decoder in the In menu. With the decoder selected, press K2 to open its settings. K3 closes them.

| Decoder | Channels | Settings |
|---------|----------|----------|
| User | CH1 to CH4 | None, no decoding |
| SPI | CH1 = MOSI, CH2 = MISO, CH3 = SCK, CH4 = CS | CS enable, clock polarity, clock phase, bit order, word size (8), format |
| I2C | CH1 = SDA, CH2 = SCL | R/W bit set 0, format |
| UART | CH1 | Baud 4800 to 921600, bit order, format. 8 data bits, 1 stop bit, no parity |
| CAN | CH1 = CAN bus (RX or TX level) | Rate 1000K to 20K, format, invert |
| USB | CH1 = D+, CH2 = D- | Low or Full speed, format |
| DMX512 | CH1 | Format |
| SWD | CH1 = SWCLK, CH2 = SWDIO | Format |

* SPI, I2C and UART are the original decoders. Every decoder has a format setting: ASCII, DEC or HEX.
* CAN shows ID, DLC and data bytes. A frame with a bad CRC is marked with "!". A frame that starts before the capture begins is dropped.
* USB shows packets (token, data, handshake). Low speed is 1.5 Mbit/s, full speed is 12 Mbit/s.
* DMX512 shows the break and each slot (250 kbaud, 8N2).
* SWD shows DP and AP reads and writes with address and data.
* Use a timebase fine enough for the bit rate. Full speed USB needs the fastest timebases.
* CAN: connect CH1 to the logic level of the transceiver RXD or TXD pin, not to CANH or CANL.

### Outputs

Select the output in the Out menu, then press OK while the menu is open, or press OK while the unit waits for a capture (after SMPL).

| Output | Pin | Sends |
|--------|-----|-------|
| PWM | P1 = PWM1_CH1, P2 = PWM1_CH2 | Continuous square waves, no OK press needed. Settings (K2): enable, frequency 1 kHz to 1 MHz, duty 10% to 90% per channel. PWM2 has the same settings, its pins are not labelled |
| SPI | P1 = MOSI, P2 = MISO, P3 = SCK, P4 = CS | 8 bytes "LA104SPI" |
| I2C | P1 = SDA, P2 = SCL | Two writes: device 0x01, register 0x00, data 0x04, then device 0x10, register 0x22, data 0x33. Device byte sent as is, about 310 kHz, SDA released high in the ACK slot, so a loopback shows NACK. A pulse preamble, five dummy SDA falls and 24 us of idle come first, so the trigger has some falls to skip. Both pins are driven push-pull, so only use it for loopback tests |
| UART | P1 = UART_TX | 9 bytes "LA104UART", 8N1, baud rate set in the output sub menu (default 115200), 2 idle bits between bytes, 12 idle bits and a short pulse preamble first. Settings files saved before this row load 4800. |
| CAN | P1 = CAN_TX | ID 0x123, data "LA104", 500 kbit/s, no ACK |
| DMX | P1 = DMX_TX | Start code 00, then 01 80 FF |
| USB | P1 = D+, P2 = D- | Low speed SOF 0 to 6, SETUP, DATA0, ACK. The first SOFs give the trigger some packets to skip |
| SWD | P1 = SWCLK, P2 = SWDIO | 72 idle clocks, line reset, JTAG to SWD, line reset, IDCODE read. The idle clocks give the trigger some falls to skip |

Loop an output back to a channel to test a decoder, for example CAN P1 to CH1 with the CAN decoder at 500K. Start the capture first, then press OK (K4). The FPGA needs about 10 edges before it can trigger, so the CAN and DMX512 outputs start with a burst of short pulses. Choosing CAN or changing its bit rate sets the timebase, see "Trigger presets".

### Trigger presets

Changing the decoder, or one of its settings, sets the trigger. This overwrites trigger edits made by hand. CAN also sets the timebase.

| Decoder | Trigger |
|---------|---------|
| User, UART, SWD | CH1 falling edge |
| I2C | GEQ_W, SDA high for 20 us, then the START edge |
| SPI | CS (CH4) active edge, from the CS polarity setting |
| USB | CH1 edge that starts a packet: rising at low speed, falling at full speed |
| CAN | GEQ_W, idle of 10 bit times, then the start of frame. Also sets the timebase to the coarsest one not above the idle time (20 uS/div at 500K), so the width is exact |
| DMX512 | GEQ_W, break of 88 us, then the end of the break |

* The width follows the timebase while you do not edit TriWidth by hand. At the fastest timebases the TriWidth limit (55) makes the width shorter than the preset.
* CAN with Invert set and the DMX512 trigger are not yet tested on hardware.

### Auto zoom

After a capture, hold K3 and press K4. The timebase is set to the smallest one that shows the whole capture, and the view jumps to the start. The next capture uses the timebase you had before, unless you changed it by hand.

Hold K1 and press K2 to zoom to the decoded data instead. The timebase is set so the first to the last decoded frame fills the screen, with a small margin. It does nothing when the decoder is User or nothing was decoded.

### Saving

File menu: SaveBmp, SaveCsv, SaveVcd, SaveDec, AutoSave, SaveSet, LoadSet, SaveSr. Press OK on a Save item to save to the USB disk. The number is the next file number (up to 255).

* SaveVcd: one wire per channel with timestamps, opens in PulseView and GTKWave.
* SaveSr: DATAnnn.SR, a sigrok session (zip) with the four channels at the capture sample rate. In PulseView use File, Open. Captures longer than 4194304 samples (about 42 ms) are decimated and the file carries the lower sample rate, so pulses shorter than one decimated sample are lost.
* SaveDec: the decoded frames of the last capture as DEC_nnn.CSV, one row per frame with the start time in ns. Supported for CAN, USB, DMX512, SWD, SPI, I2C and UART. User decoders give "NoD". All decoders store their frames in the same frame list (up to 448 frames per capture). Columns for SPI: Mosi, Miso, Bits (hex, one row per word). I2C: Start, Addr, Rw, Byte, Ack (Addr and Rw only on the first byte). UART: Byte, StopOk (CH1, sampled at bit centres).
  * CAN: Id, Ext, Rtr, Dlc, Data, CrcOk, Ack, Err
  * USB: Pid, Name, Info (SOF frame number, or address.endpoint), Len, Data (first 8 bytes), Ok
  * DMX512: Break (Value = length in us) or Slot (Slot number, Value, FrameErr)
  * SWD: Packet (Port, Dir, Addr, Ack, Data, ParityOk) or Reset
* SaveSet / LoadSet: the setup (input type, timebase, trigger, measure and output settings, protocol parameters) as SET_nnn.BIN, 512 bytes. SaveSet writes the next free number. LoadSet loads the number shown, set it with the wheel; after a save or at power on it points to the newest file. Menu position, file counters, AutoSave, volume, backlight and power settings are not changed by a load. A file that is not a valid LA104 setup shows "Err". Setting, Save still keeps the current setup in internal flash.
* AutoSave: Off, VCD, CSV, BMP or DEC. When set, every capture that finishes is saved in that format. The setting is kept with Setting, Save.

### Web viewer

`web/la104.html` and `web/la104.js` view saved files in the browser: DATAnnn.VCD or DATAnnn.CSV for the waveform and DEC_nnn.CSV for the decoded frames. Open the files, or open the USB drive in a browser with the File System Access API. Serve both files from the same origin; the script is external so a strict CSP works.

## Flashing

Power on with the first button held, then copy the .hex file to the DFU drive, or use the script. Unmount the drive first.

* Linux/macOS: `sudo python3 tools/dfuload.py /dev/sdX cp LA104_APP.hex`
* Windows (Administrator prompt): `py tools\dfuload.py D: cp LA104_APP.hex`

### About

Setting menu, item About. Shows author, web, code and donation link, hardware info from the BIOS (product, revision, MCU, DFU version, serial, battery) and the build date. K3 or K4 returns.

![About](https://github.com/user-attachments/files/35971250/IMG_000.BMP)

### SysInfo

Setting menu, item SysInfo. Shows product number, vendor string, license state, LCD and FPGA model, USB disk spec and capacity, MCU flash size, the MCU unique ID, external power and the FPGA clock path (MCO, PA8, TIM1 registers, core clock). K3 or K4 returns.

![SysInfo](https://github.com/user-attachments/files/35969902/IMG_000.BMP)



### Sample rate per decoder

Each decoder (SPI, I2C, UART, USB, CAN, DMX, SWD) has a Sample Rate row in its input sub menu: 50M, 100M (default) or 133M. The rate is set by the TIM1 period on PA8 (ARR 7, 3 or 2) and applied when the decoder or the row is changed and before each capture. Time bases, markers, decoder timing, CSV, VCD and SaveSr follow the rate in use. CAN and UART fall back to a lower rate when their idle trigger width (10 bit times) would not fit the 16 bit trigger counter (CAN 20K at 133M, UART below 38400 baud at 133M). At UART 4800 even 50M is too fast and the width is clamped to 6 bit times. 200M (ARR 1) is not offered: RateTest on a device captured only 12 edges there. At 133M the sample period is 7.5 ns, VCD uses a 1 ps timescale and SaveSr states 133333333 Hz. At 50M the 10 ns time base step is rounded to one sample. Settings files saved before this row exist load it as 50M.

### RateTest

Setting menu, item RateTest. Wire P1 to CH1. K4 sends 500 pulse slots of 2 us, timed by the CPU cycle counter, captures them and shows the sample rate from the counts per slot (100.00 MHz expected). K2 does the same, then lowers the TIM1 period on PA8 (the FPGA clock, see SysInfo) one step at a time, measures at each step, and restores the original value. A bad step can leave capture dead until a power cycle. The last capture is replaced by the test capture. K3 or K4 returns.
## Notes for use

If you press K4 (OK) while the system is waiting for a capture, it will trigger the output mode to send data out the P pins

You can connect to SWD through the USB port if you wire up D+ to SWDIO (Green USB) and D- to SWCLK (White USB).

