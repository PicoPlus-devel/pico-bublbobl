# pico-bublbobl

**pico-bublbobl** is an emulator of Taito's arcade games **Bubble Bobble** and **Tokio** (1986) for RP2350-based microcontroller boards, with video and audio over HDMI. Besides HDMI, LCD screens are supported, starting with the [Fruit Jam Touch Deck](#fruit-jam-touch-deck) and the [PicoPocket handhelds](#picopocket-and-picopocket-royale). It emulates the board both games run on: three Z80 CPUs (the game, a second CPU that shares its RAM, and the sound CPU), the microcontroller of each game (Bubble Bobble's Motorola MC6801U4, Tokio's MC68705P5 behind Taito's interface), the video, which draws everything as columns of tiles, and the sound: a Yamaha YM2203 and, in Bubble Bobble, a Yamaha YM3526. The emulation is based on the bublbobl driver of [MAME](https://www.mamedev.org/) with MAME's Taito 68705 interface, MAME's Z80, 6801 and 68705 cores, MAME's YM2203 emulation, and emu8950 for the YM3526.

It runs on the [Adafruit Fruit Jam](https://www.adafruit.com/product/6200), the [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107) or a Raspberry Pi Pico 2 with the Adafruit DVI breakout, the [Murmulator M2](https://murmulator.ru), the [Adafruit Feather RP2350 with HSTX Port](https://www.adafruit.com/product/6130), the [Olimex RP2040-PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/RP2040-PICO-PC/) with a Pimoroni Pico Plus 2 or a Raspberry Pi Pico 2, the [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3), and the [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero); see [Supported hardware](#supported-hardware). PSRAM is optional: on a board without it, the games run from the board's flash memory; see [Boards without PSRAM](#boards-without-psram).

The Adafruit Fruit Jam can also be used with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor; see [Fruit Jam Touch Deck](#fruit-jam-touch-deck). The [PicoPocket and PicoPocket Royale](#picopocket-and-picopocket-royale) handhelds, with a Raspberry Pi Pico 2, run it with their own display, buttons and speaker.

It uses the same menu, display, audio and controller framework as this family of emulators:

- NES: [pico-infonesPlus](https://github.com/PicoPlus-devel/pico-infonesPlus)
- Super Nintendo: [pico-snesPlus](https://github.com/PicoPlus-devel/pico-snesPlus)
- Sega Master System / Game Gear: [pico-smsplus](https://github.com/PicoPlus-devel/pico-smsplus)
- Game Boy / Game Boy Color: [pico-peanutGB](https://github.com/PicoPlus-devel/pico-peanutGB)
- Sega Mega Drive / Genesis: [pico-genesisPlus](https://github.com/PicoPlus-devel/pico-genesisPlus)
- OutRun: [pico-outrun](https://github.com/PicoPlus-devel/pico-outrun)
- 1943 and 1943 Kai: [pico-1943](https://github.com/PicoPlus-devel/pico-1943)
- Salamander and Lifeforce: [pico-salamander](https://github.com/PicoPlus-devel/pico-salamander)
- Double Dragon and Double Dragon II: [pico-ddragon](https://github.com/PicoPlus-devel/pico-ddragon)
- Contra: [pico-contra](https://github.com/PicoPlus-devel/pico-contra)
- Rastan: [pico-rastan](https://github.com/PicoPlus-devel/pico-rastan)
- Teenage Mutant Ninja Turtles and M.I.A.: [pico-tmnt](https://github.com/PicoPlus-devel/pico-tmnt)
- Golden Axe, Altered Beast and other System 16 games: [pico-system16](https://github.com/PicoPlus-devel/pico-system16)
- RoboCop: [pico-robocop](https://github.com/PicoPlus-devel/pico-robocop)
- RoboCop 2: [pico-robocop2](https://github.com/PicoPlus-devel/pico-robocop2)
- Phoenix: [pico-phoenix](https://github.com/PicoPlus-devel/pico-phoenix)
- Moon Cresta: [pico-mooncresta](https://github.com/PicoPlus-devel/pico-mooncresta)
- Pac-Man, Galaga, 1942 and other games: [pico-galagino](https://github.com/PicoPlus-devel/pico-galagino)

**The ROM sets are not included and must be supplied by the user.** They are copyright Taito and are not distributed with this project.

**updateAll can download the ROM sets.** updateAll, the ROM set installer included in every release as `updateAll.exe` (Windows; a Python version for Linux and macOS is available in pico-bootLoader), downloads the two sets from a third-party database when they are not at hand and installs them on the SD card. The user remains responsible for holding the rights to the sets. See [Game data](#game-data).

The emulator can also be started from [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), where it appears in the Arcade category.

***

## Getting started

1. **Flash the emulator.** Download the `.uf2` for your board from the [Releases](https://github.com/PicoPlus-devel/pico-bublbobl/releases) page; the possible configurations are listed under [Supported hardware](#supported-hardware), with the file name for each board and a link to the wiring instructions. Hold BOOTSEL, connect the board over USB, and copy the `.uf2` onto the `RP2350` drive that appears.
2. **Prepare the SD card.** Format a microSD card as FAT32 (recommended) or exFAT. The board creates the folders `/roms/arcade/BUBLBOBL` and `/roms/arcade/TOKIO` the first time it starts with the card inserted, and shows which files are missing.
3. **Copy the ROM sets.** Copy MAME's `bublbobl.zip` into `/roms/arcade/BUBLBOBL` and `tokio.zip` into `/roms/arcade/TOKIO`, with a card reader or through [USB drive mode](#usb-drive-mode) from the screen that reports the missing files. One of the two games is enough. The ROM sets are not part of this project, and holding the rights to them is the user's responsibility; [Game data](#game-data) describes which versions are accepted and how the files are recognised, and how `updateAll`, included in every release, installs the sets from a Windows computer.
4. **Play.** Insert the card and power on the board. With both games on the card, a carousel shows the title screen of each with its name and version to the right of it, the selected game in colour: **UP** and **DOWN** select one, **A** or **START** starts it, and **SELECT** opens the settings menu. The bottom line shows the buttons with the names they have on the connected controller, such as O on a DualShock 4. With **Pictures in list** turned off in the settings menu, the carousel is a list of names only. The game played last is preselected; the carousel waits until a game is chosen. When pico-bootLoader's attract mode starts the emulator, the selection moves between the two games and stops on a randomly chosen one, which blinks and then starts. Any button stops it. Loading takes about a second. Press **SELECT** to insert a coin and **START** to start a game.

***

## Screenshots

The [graphical menu](#graphical-menu) of the program:

<table>
  <tr>
    <td><img width="250" alt="The splash screen, with an arcade cabinet and the credits" src="docs/screenshots/menu-splash.png" /></td>
    <td><img width="250" alt="The game list, with the title screens of the games" src="docs/screenshots/menu-list.png" /></td>
    <td><img width="250" alt="The settings menu over a running game" src="docs/screenshots/menu-settings.png" /></td>
  </tr>
  <tr>
    <td align="center">Splash screen</td>
    <td align="center">Game list</td>
    <td align="center">Settings over the running game</td>
  </tr>
</table>

The games as the emulator draws them. The pictures were captured with the [host test harness](#host-test-harness), which runs the same emulation as the firmware: Bubble Bobble's 256 x 224 picture, and Tokio upright, as the board shows it with *Tate mode* off. `tools/screenshots.sh` makes them again from your own ROM sets.

<table>
  <tr>
    <td><img width="256" alt="Bubble Bobble: the title screen" src="docs/screenshots/bublbobl-title.png" /></td>
    <td><img width="256" alt="Bubble Bobble: the introduction, Bub and Bob in bubbles under the story text" src="docs/screenshots/bublbobl-story.png" /></td>
    <td><img width="256" alt="Bubble Bobble: round 1, enemies trapped in bubbles, fruit to collect" src="docs/screenshots/bublbobl-round1.png" /></td>
  </tr>
  <tr>
    <td><img width="224" alt="Tokio: the title screen" src="docs/screenshots/tokio-title.png" /></td>
    <td><img width="224" alt="Tokio: the plane over the Capitol at the start of the game" src="docs/screenshots/tokio-capitol.png" /></td>
    <td><img width="224" alt="Tokio: the plane over the city, firing at an enemy plane" src="docs/screenshots/tokio-city.png" /></td>
  </tr>
</table>

***

## Status and limitations

> [!NOTE]
> This is work in progress. Bubble Bobble and Tokio run with sound on the Adafruit Fruit Jam; the other boards need more testing.

Worth knowing before you start:

- **PSRAM is optional.** On a board with PSRAM, the games' data, about 1.3 MB, is built there each time a game starts. On a board without PSRAM, it is copied into the board's flash the first time a game starts. See [Boards without PSRAM](#boards-without-psram).
- **The games run at 60 Hz**, the refresh rate of the HDMI output, one frame of the arcade board per frame of the display. The arcade board runs at 59.19 Hz, so the games run about 1.4% faster than in the arcade. The sound chips keep their pitch: they are rendered in real time.
- **Every picture is drawn.** Should a frame ever need more time than the display allows, every other picture is drawn while the game and its sound keep running at 60; on the Fruit Jam this happens only for a moment when a game starts.
- **Tokio is a vertical game.** With *Tate mode* off it is shown upright, between black borders; *Tate mode* shows it full screen for a monitor turned on its side. See [Tate mode](#tate-mode).
- **Two players**, each with a controller.
- **No save states, and high scores are not kept.** A high score survives until the board is reset or powered off.
- **The DIP switches start at MAME's defaults.** They can be changed in the settings menu; see [DIP switches](#dip-switches).
- **Tokio's attract mode is nearly silent**, as in the arcade: with *Demo sounds* on, it plays a short sound once every four rounds of the demonstration, about every three minutes.
- Development and testing take place on the host test harness and on the Adafruit Fruit Jam. The other supported boards are built by the release workflow but need more testing. Running without PSRAM has been tested on the Fruit Jam with the *Disable PSRAM* setting.

***

## Game data

Two MAME sets are supported, in several versions:

| Game | MAME set | SD card folder |
| --- | --- | --- |
| Bubble Bobble | `bublbobl` (Japan, Ver 0.1), or its clones `bublbobl1` (Japan, Ver 0.0), `bublboblr` (US, Ver 5.1) and `bublboblr1` (US, Ver 1.0) | `/roms/arcade/BUBLBOBL` |
| Tokio | `tokio` (newer), or its clones `tokioo` (older) and `tokiou` (US) | `/roms/arcade/TOKIO` |

The versions of a game differ in the program ROMs of the main CPU. The first complete one is used, in the order of the table. The bootlegs, which run without the microcontroller, are not offered. MAME's `bublbobl.zip` takes about 1.4 MB on the card, `tokio.zip` about 0.4 MB.

Copy a set to its folder in either form:

- **The zip as it is**: `bublbobl.zip`, `tokio.zip`. Merged, split and non-merged sets all work. In MAME's merged zips the clones are in subfolders of the archive; they are found there. A split clone set, such as `tokiou.zip`, needs its parent's zip, `tokio.zip`, in the same folder.
- **The files, unzipped.** Subfolders named after the set or its clones (`bublbobl`, `bublboblr`, ...), which unzipping commonly produces, are searched as well.

Files are recognised by their size and CRC32, so a corrupt or different file is never loaded, and their names do not matter. Unzipped files under their MAME names, as updateAll installs them, are found faster: their CRC32 is checked when the game is started rather than when the board starts. Tokio's PLD is not needed. The board creates both folders on first start.

**updateAll installs the sets.** `updateAll.exe`, a program for Windows 10 and 11, is included in every release of pico-bublbobl, among the files at the end of the release page. It runs on a computer with the SD card inserted: it takes `bublbobl.zip` and `tokio.zip` from a folder of your choice, or downloads them when they are not there, and writes the sets, unzipped, into `/roms/arcade/BUBLBOBL` and `/roms/arcade/TOKIO`. It installs the Japanese version 0.1 of Bubble Bobble, `bublbobl`, and the newer version of Tokio, `tokio`. It is a single file and needs no installation. The program is not signed, so Windows may show "Windows protected your PC" the first time it is started; select **More info**, then **Run anyway**.

1. Start `updateAll.exe`. It selects a removable drive by itself; under **SD card**, check that it is the card, or choose another.
2. Under **Zip folder**, choose the folder with the MAME zips you already have, if any.
3. Under **Sets to install**, untick the sets that are not wanted. updateAll also installs the sets of other applications of this family, such as pico-galagino and pico-outrun; pico-bublbobl needs only the sets **Bubble Bobble** and **Tokio**, or one of them. The **Status** column shows which sets are already complete on the card.
4. Select **Install**.

By default, zips that are not in the zip folder are downloaded from [ArcadeROMsDB_MiSTer](https://github.com/zakk4223/ArcadeROMsDB_MiSTer), a third-party database that is not part of this project. The user is responsible for holding the rights to the ROM sets, whether they are supplied as zips or downloaded. To use only your own zips, untick **Download missing files**.

updateAll is maintained in [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), whose SD-card archive carries it as well. The same installer is also available there as a Python script, `updateAll.py`, for Linux and macOS, and as a PowerShell script, `updateAll.ps1`. The [updateAll README](https://github.com/PicoPlus-devel/pico-bootLoader/blob/main/updateAll/README.md) describes all three and their options.

When no version of either game is complete, the board shows a screen that names the missing files. **SELECT** opens the settings menu from that screen; its *USB drive mode* shows the SD card on a computer, so the ROM sets can be copied to it without removing the card. After leaving the menu, the board restarts and looks for the sets again.

***

## Supported hardware

An RP2350 board is required, and video must run over HSTX or go to the display of the [Fruit Jam Touch Deck](#fruit-jam-touch-deck) or of the [PicoPocket handhelds](#picopocket-and-picopocket-royale). PSRAM is optional; see [Boards without PSRAM](#boards-without-psram). Only the nine hardware configurations below are built; the build stops with an error for RP2040 boards and for the configurations that use the bit-banged PicoDVI driver.

| HW_CONFIG | Hardware | Binary |
| --- | --- | --- |
| 2 | [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107) with the [Adafruit DVI Breakout](https://www.adafruit.com/product/4984) and a microSD breakout, on a breadboard or on the [PicoNES PCB](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md). A Raspberry Pi Pico 2, which has no PSRAM, runs the games from flash. | `picoBubbleBobble_AdafruitDVISD_pico2_arm.uf2` |
| 8 | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) | `picoBubbleBobble_AdafruitFruitJam_arm_piousb.uf2` |
| 13 | [Murmulator M2](https://murmulator.ru) | `picoBubbleBobble_MurmulatorM2_arm.uf2` |
| 14 | [Adafruit Feather RP2350 with HSTX Port](https://www.adafruit.com/product/6130), with or without PSRAM, TLV320DAC3100 I2S DAC and microSD breakout | `picoBubbleBobble_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2` |
| 15 | [Olimex RP2040-PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/RP2040-PICO-PC/) with a Pimoroni Pico Plus 2 or a Raspberry Pi Pico 2 | `picoBubbleBobble_OlimexPicoPC_arm.uf2` |
| 17 | [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3) | `picoBubbleBobble_PicoComputer3_arm.uf2` |
| 18 | [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) | `picoBubbleBobble_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2` |
| 19 | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) | `picoBubbleBobble_AdafruitFruitJamTouchDeck_arm_piousb.uf2` |
| 20 | [PicoPocket](https://github.com/Megazoids-Hut/PicoPocket) and [PicoPocket Royale](https://github.com/Megazoids-Hut/PicoPocket-Royale) handhelds with a Raspberry Pi Pico 2 | `picoBubbleBobble_PicoPocket_arm.uf2` |

Notes per configuration:

- **HW_CONFIG 8**: no additional hardware is required apart from one or two USB game controllers. Button 2 switches the NeoPixel VU meter on and off.
- **HW_CONFIG 14**: the Feather RP2350 is sold [with 8 MB PSRAM onboard](https://www.adafruit.com/product/6130) and [without PSRAM](https://www.adafruit.com/product/6000). The variant without PSRAM runs the games from its 8 MB of flash, which has room for every game, or uses a PSRAM chip when one is soldered onto the board.
- **HW_CONFIG 15**: a standard Raspberry Pi Pico 2 runs the games from flash; its 4 MB, less the 260 KB that pico-launcher keeps at the end, have room for every game. A board with 8 MB of PSRAM uses it, with its chip select on GPIO 8 or GPIO 47. A NES or SNES controller can be connected to the UEXT connector: clock on GPIO 5, latch on GPIO 9 and data on GPIO 20.
- **HW_CONFIG 17**: the Pico Computer 3 has 8 MB of PSRAM on the board. Up to two NES or SNES controllers and a Wii Classic controller connect to its I/O header H4; see [Pico Computer 3](https://github.com/PicoPlus-devel/pico-infonesPlus#pico-computer-3) in the pico-infonesPlus readme.
- **HW_CONFIG 18**: a PCB for the [Waveshare RP2350-PiZero](https://www.waveshare.com/rp2350-pizero.htm), designed by Liu Szuping ([szuping](https://github.com/szuping)). Without PSRAM the games run from flash. PSRAM is optional and has to be soldered onto the RP2350-PiZero; a board that combines it with a non-Winbond flash chip needs the [flash_config fix](https://github.com/PicoPlus-devel/pico-infonesPlus#psram-with-a-non-winbond-flash-chip) first. During play, some TVs and monitors lose the picture for a few seconds at a time, while others show it without interruption. This is a limitation of the RP2350-PiZero at 384 MHz. See [PCB with Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) in the pico-infonesPlus readme.
- **HW_CONFIG 19**: the Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display in place of a monitor; see [Fruit Jam Touch Deck](#fruit-jam-touch-deck).
- **HW_CONFIG 20**: the PicoPocket and PicoPocket Royale handhelds; see [PicoPocket and PicoPocket Royale](#picopocket-and-picopocket-royale).
- **Audio** is sent over HDMI by default. Configurations 8, 13, 14, 17 and 18 also have an I2S audio output, selected with *External Audio* in the settings menu; on the Fruit Jam, plugging in headphones selects it automatically. Configuration 2 has HDMI audio only. Configuration 15 plays the sound through HDMI and the board's audio jack at the same time. Configuration 19 has no HDMI output and always plays the sound through the speaker or the headphone jack of the Fruit Jam, configuration 20 through the speaker of the handheld (on the PicoPocket Royale also its headphone jack).

### Boards without PSRAM

A game's data does not fit in the internal SRAM of the RP2350. On a board with PSRAM it is built there each time the game starts. On a board without PSRAM, such as a Raspberry Pi Pico 2, it is copied into the board's flash memory, after the program, the first time the game is started: a screen shows the progress of the copy, the board restarts, and the game starts. Later starts use the copy and take a fraction of a second. The flash holds one game at a time; starting another game copies that one over it. On the Adafruit Fruit Jam, with its PSRAM switched off by the *Disable PSRAM* setting, the copy of Bubble Bobble took 6 seconds, and the game ran at full speed from flash.

The flash a game needs:

| Game | Flash |
| --- | --- |
| Bubble Bobble | 832 KB |
| Tokio | 832 KB |

A board with 4 MB of flash, such as the Raspberry Pi Pico 2, also when it is in a PicoPocket handheld, has room for about 3 MB after the program, enough for every game.

Started from pico-bootLoader, the program sits 512 KB further into flash, so the room is 512 KB less, and every game still fits. Another application that the loader writes into flash can overwrite the copy, which is then made again the next time the game starts. The loader's attract mode starts the emulator on boards without PSRAM as well; it picks only games that fit, and copies the game it picks first when that game is not in flash.

For wiring and assembly instructions, see the setup sections of the [pico-infonesPlus README](https://github.com/PicoPlus-devel/pico-infonesPlus#setup). Flashing works the same for every board: hold BOOTSEL while connecting the board over USB, then copy the `.uf2` file onto the USB drive that appears.

***

## Overclocking

All nine configurations run at **384 MHz at 1.35 V**, as pico-salamander and pico-outrun do. The clock is fixed, and the *Overclock* entry of the settings menu is not shown. The three Z80s, the microcontroller and the drawing run on the first core; the second core feeds the display and renders the sound chips in between, a frame behind. When a frame takes longer than the display allows, pictures are left out (see [Status and limitations](#status-and-limitations)), so the game and its sound keep their speed.

Use this software at your own risk. I am not responsible in any way for damage to your board and/or connected peripherals caused by using this software or by incorrect wiring or voltages.

***

## Fruit Jam Touch Deck

<img src="docs/images/TouchDeck.jpg" width="400" alt="The Fruit Jam Touch Deck 2.8-inch display (Rev A) on a Fruit Jam">

The [Adafruit Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) is a 320 x 240 display that plugs onto the Fruit Jam and is used instead of a monitor. There is no HDMI output. Flash `picoBubbleBobble_AdafruitFruitJamTouchDeck_arm_piousb.uf2` instead of the Fruit Jam binary.

- Bubble Bobble is shown as on a monitor, one pixel of the game to one pixel of the display.
- Tokio, with *Tate mode* off, is shown upright, and all lines of its picture are scaled to the 240 lines of the display; a line of the display that falls between two lines of the picture shows a mix of both. *Bottom left* and *Bottom right* show it one pixel of the game to one pixel of the display, for the Fruit Jam turned on its side as described for a monitor; see [Tate mode](#tate-mode).
- The settings menu does not offer the screen mode, the scanline type, *External Audio* or the overscan fix for the menus: the display has no scanlines and no overscan, and the sound always comes from the speaker or the headphone jack of the Fruit Jam.
- The touch screen and the buttons of the Touch Deck are not used.
- The USB-C port of the Fruit Jam appears on a computer as a serial port that carries the emulator's log messages, and in [USB drive mode](#usb-drive-mode) also as a drive.

***

## PicoPocket and PicoPocket Royale

| PicoPocket | PicoPocket Royale |
|:--|:--|
| <img src="docs/images/PicoPocket.jpg" height="320" alt="A PicoPocket handheld"> | <img src="docs/images/PicoPocketRoyale.jpg" height="320" alt="A PicoPocket Royale with the pico-infonesPlus menu on its display"> |
| Photo: [Megazoid](https://github.com/Megazoids-Hut) | Photo: [Gavin Knight](https://github.com/DynaMight1124) |

The [PicoPocket](https://github.com/Megazoids-Hut/PicoPocket) and the [PicoPocket Royale](https://github.com/Megazoids-Hut/PicoPocket-Royale) are handhelds by Megazoid's Hut, built around a Raspberry Pi Pico or Pico 2. They have a 320x240 display, a D-pad, four buttons, a speaker and a microSD card slot. The PicoPocket is also described on [Hackster.io](https://www.hackster.io/megazoid/picopocket-cb00f7). Both use the same file, `picoBubbleBobble_PicoPocket_arm.uf2`. This emulator needs an RP2350, so it runs only on the Pico 2 versions of the handhelds.

- **Controls:** the D-pad, A and B are the controller of player 1, with the buttons of a NES controller: **B** blows a bubble (Tokio: shoots) and **A** jumps (Tokio: drops a bomb). X (top left) is SELECT, which inserts a coin, and Y (top right) is START, so X + Y opens the settings menu.
- **Picture:** as on the [Fruit Jam Touch Deck](#fruit-jam-touch-deck), and the settings menu leaves out the same entries. The display takes about 19 ms to receive a picture, so it shows about 52 pictures per second; the game itself keeps its full speed.
- **Colors:** the display of the PicoPocket (2 inch) needs its colors inverted, the display of the PicoPocket Royale (2.8 inch) does not. Colors are not inverted by default. If the picture looks like a photographic negative, set **Invert Colors** in the settings menu to ON. The choice is stored in `/lcd.txt` on the SD card and applies to every emulator and to [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). The file can also be written on a computer: the line `INVERT=1` inverts the colors, `INVERT=0` does not.
- **Sound:** through the speaker, and on the PicoPocket Royale also through the headphone jack. *Volume* in the settings menu sets the level.
- **No PSRAM:** a game is copied into the handheld's flash the first time it starts; see [Boards without PSRAM](#boards-without-psram). Both games fit in 4 MB of flash, also when the emulator is started from pico-bootLoader.

***

## SD card setup

The SD card holds the ROM sets and the settings, and is required.

1. **The ROM sets.** Format the card as FAT32 (recommended) or exFAT and copy the sets into `/roms/arcade/BUBLBOBL` and `/roms/arcade/TOKIO`; see [Game data](#game-data). The folders are created automatically on first start.
2. **Settings.** Screen mode, audio output, *Tate mode* and the other options of the settings menu are stored in `/settings_ARC.dat` in the root of the card. The file is shared by all arcade games of this family. The DIP switches are kept in `/SAVES/BUBLBOBL/BUBLBOBL.DIP` and `/SAVES/BUBLBOBL/TOKIO.DIP`, and the game chosen last in `/SAVES/BUBLBOBL/LASTSET.TXT`.

There are no save files: the games have no save states, and high scores are not written to the card.

***

## Graphical menu

<img src="docs/screenshots/menu.png" alt="The splash screen, the game list, the settings over a running game and the list with another game selected">

- The game list, the settings and the messages have the same look, with the colors selected with **Theme** in the settings menu: *Dark*, *Light* or *NES grey*. The settings open in a panel; during a game, the game remains visible around and through it.
- Changed settings are saved when the settings are closed, also when that is done with an entry such as *Reset Game*. **UNDO** takes back the changes made since the settings were opened, and **DEFAULT** restores the default values; SELECT goes to these two buttons. A change that restarts the board or the game asks for confirmation first.
- The monitor of the cabinet on the splash screen shows a title screen and a few seconds of the game, repeated for as long as the splash screen is shown.
- A short tune is played with the splash screen, and the line under the title ends in a firework on its last chord. The game list then opens as a circle from the firework. The tune starts 4 seconds after the video signal, because a monitor needs a few seconds before it shows a picture. Any button closes the splash screen and ends the tune. The tune can be turned off with **Startup tune** in the settings menu. The splash screen is not shown when the emulator is started from pico-bootLoader.
- With **Pictures in list** in the settings menu, opened from the game list, the title screens in the list are turned on or off.
- While a game is read from the SD card into PSRAM, its title and a progress bar are shown.
- With **Button clicks** in the settings menu, a short click is heard when a button is pressed in the game list or the settings. It is off by default.
- **System info** in the settings menu shows the version, the board the program was built for, a QR code that links to this repository, and the available space and size of the SD card, the flash memory, the internal SRAM and PSRAM.

***

## USB drive mode

The SD card can be handed to a computer as an ordinary USB mass storage device, so the ROM sets can be copied onto it without moving the card to a card reader.

Open the settings menu (**SELECT** in the carousel, **SELECT + START** during a game), select **USB drive mode**, and connect the board's USB port to a computer. The card is unmounted and appears on the computer as a removable drive. Copy or delete files, then eject the drive on the computer: the card is remounted and the game resumes.

**B** also leaves the screen. If no computer has claimed the drive within twenty seconds, it closes by itself. The entry is also available on the screen that reports missing game data; after leaving the menu from that screen, the board restarts and looks for the sets again.

On the Fruit Jam with the [Touch Deck](#fruit-jam-touch-deck) (HW_CONFIG 19), the USB-C port is also the serial port for log messages. Entering and leaving USB drive mode disconnects and reconnects the port for about a second, as the drive is added to it and removed again.

***

## Controllers

| Controller | What works |
| --- | --- |
| USB gamepad (XInput, DualShock 4 / DualSense, generic HID, 8BitDo) | Everything. The *Button Layout* setting chooses the buttons; see [In-game controls](#in-game-controls). |
| USB keyboard | Everything: the arrow keys move, **Z** or **V** blows a bubble (Tokio: shoots), **X** or **C** jumps (Tokio: drops a bomb), **S** is Start and **A** is Coin. In the menus, Enter selects and Esc goes back. |
| SNES controller on the GPIO port | Everything. |
| NES controller (USB or GPIO port) | Everything: **B** blows a bubble (Tokio: shoots) and **A** jumps (Tokio: drops a bomb). |
| Buttons of the PicoPocket handhelds | As the NES controller, for player 1. **X** (top left) is Select and **Y** (top right) is Start; see [PicoPocket and PicoPocket Royale](#picopocket-and-picopocket-royale). |
| Wii Classic / SNES-Classic-mini pad (I2C port) | Everything, with the same button labels as the SNES controller. Player 1 only. |

The first USB controller or keyboard, the controller on the first GPIO port, the Wii Classic controller and the buttons of the PicoPocket handhelds are combined into player 1; the second USB controller and the controller on the second GPIO port into player 2.

***

## In-game controls

Both cabinets have an eight-way joystick and two buttons for each player. In Bubble Bobble, button 1 blows a bubble and button 2 jumps; in Tokio, button 1 shoots at planes and button 2 drops a bomb on targets on the ground.

On a NES controller, **B** blows a bubble (Tokio: shoots) and **A** jumps (Tokio: drops a bomb). On a controller with four face buttons (SNES, Xbox, PlayStation, Wii Classic), the *Button Layout* setting in the settings menu chooses the buttons, as in pico-infonesPlus. **NES**, the default, uses them as a NES controller: the bottom button blows a bubble and the right one jumps; the left button also blows a bubble and the top one also jumps. **SNES** uses them as SNES games do: the left button blows a bubble and the bottom one jumps; the right button also blows a bubble and the top one also jumps. All arcade games share the setting.

| Action | NES controller | Button Layout SNES | Button Layout NES | Keyboard |
| --- | --- | --- | --- | --- |
| Button 1: bubble (Tokio: shoot) | B | Y or A | B or Y | Z or V |
| Button 2: jump (Tokio: bomb) | A | B or X | A or X | X or C |

The two layout columns name the buttons as on a SNES controller. On an Xbox pad, SNES Y, B, A and X are X, A, B and Y; on a PlayStation pad they are Square, Cross, Circle and Triangle.

| Action | SNES / Wii Classic | Xbox pad | PlayStation pad | Keyboard |
| --- | --- | --- | --- | --- |
| Move | D-pad | D-pad | D-pad | Arrow keys |
| 1 player start | Start | Menu | Options | S |
| 2 player start | Start on the second controller | Menu on the second controller | Options on the second controller | - |
| Insert a coin | Select (on release) | View | Share | A |
| Frame rate display on/off | Start + A | Menu + B | Options + Circle | S + X |
| Settings menu | Select + Start | View + Menu | Share + Options | A + S |

A coin is inserted when SELECT is released, and only when no other button was pressed while it was held, so opening the settings menu does not insert a coin. Each controller's SELECT feeds its own coin slot. While START is held, A switches the frame rate display (in the top left corner of the screen) on or off. Button 1, the bubble (Tokio: the shot), has a rapid fire setting, *Rapid Fire on B*, named after the NES controller's button.

**SELECT + START** opens the settings menu while the game keeps its state; in the carousel, **SELECT** alone does. It offers the screen mode (with or without scanlines) and the scanline type, *Tate mode* (Tokio only), the frame rate display, audio on/off, the button layout, rapid fire on B, the external audio output on boards that have one, the volume of the speaker or audio jack on the Fruit Jam, the Feather RP2350 with the TLV320DAC3100, the Olimex RP2040-PICO-PC and the PicoPocket handhelds (a short tune plays while it is selected), *Invert Colors* on the PicoPocket handhelds, the NeoPixel VU meter on the Fruit Jam, *Reset Game*, *Quit game* (back to the menu that chooses a game, when both are on the card), the controller test screen, [USB drive mode](#usb-drive-mode), BOOTSEL mode, the [theme, startup tune and button clicks](#graphical-menu) of the menu, *System info*, the overscan fix for the menus and the [DIP switches](#dip-switches) of the game. When started from pico-bootLoader, it also offers *Return to boot loader*. Changes are saved when the menu is closed, see [Graphical menu](#graphical-menu).

### Tate mode

Tokio's monitor was turned on its side. With *Tate mode* off, the picture is shown upright in the middle of the screen. *Bottom left* and *Bottom right* show it full screen, for a monitor turned on its side: *Bottom left* for one turned clockwise, *Bottom right* for one turned the other way. Bubble Bobble is horizontal; the setting is not shown for it.

### DIP switches

While a game is running, the settings menu also lists its DIP switches, under a heading of their own. A changed switch restarts the game; the menu asks for confirmation first. **DEFAULT** selects MAME's defaults. The choices are kept per game and version, in `/SAVES/BUBLBOBL` on the SD card.

Bubble Bobble:

| Setting | Choices |
| --- | --- |
| Language | English, Japanese |
| Coin A, Coin B | 2 coins 1 credit, 1 coin 1 credit, 2 coins 3 credits, 1 coin 2 credits |
| Demo sounds | Off, On |
| Difficulty | Easy, Normal, Hard, Very hard |
| Bonus life | 20K 80K 300K, 30K 100K 400K, 40K 200K 500K, 50K 250K 500K |
| Lives | 1, 2, 3, 5 |

Tokio:

| Setting | Choices |
| --- | --- |
| Coin A, Coin B | 2 coins 1 credit, 1 coin 1 credit, 2 coins 3 credits, 1 coin 2 credits |
| Demo sounds | Off, On |
| Enemies | Few (easy), Many (hard) |
| Enemy shots | Few (easy), Many (hard) |
| Bonus life | 100K 400K, 200K 400K, 300K 400K, 400K 400K |
| Lives | 3, 4, 5, 6 |
| Language | English, Japanese |

The test modes, the cocktail table and its flipped picture are not offered.

***

## Building from source

Requirements: the Raspberry Pi Pico SDK (`PICO_SDK_PATH`), Pico-PIO-USB (`PICO_PIO_USB_PATH`) for the configurations that use it, the `arm-none-eabi` toolchain and `picotool`.

```sh
git clone --recursive https://github.com/PicoPlus-devel/pico-bublbobl.git
cd pico-bublbobl
./bld.sh -c 8 -2        # one configuration: HW_CONFIG 8 (Fruit Jam)
./bld.sh -b -c 8 -2     # the same, built for pico-bootLoader (releases_bl/)
./buildAll.sh           # every supported configuration (releases/)
./bld.sh -h             # all options
```

Every configuration must be built with `-2` (RP2350). `EXTRA_CMAKE_ARGS=-DBB_FRAME_STATS=1` prints over the serial console, every five seconds, the frame rate, the pictures drawn, the time a frame takes per part (each CPU, the sound chips, drawing), the time left before the display needs the next frame and the HDMI audio queue. The printout itself holds the first core for about two frames, which is heard as a short gap in the sound every five seconds; the normal build has none.

Three more options are for testing the flash copy of [Boards without PSRAM](#boards-without-psram). `-DFLASH_STORE_TEST=1` runs the games from the flash copy on a board with PSRAM as well. `-DFLASH_STORE_LIMIT_KB=3072` gives the copy no more flash than a Raspberry Pi Pico 2 has. In a build for pico-bootLoader (`-b`), `-DFLASH_STORE_ATTRACT_TEST=1` makes every start from the loader's menu behave as a start by its attract mode.

Generated files are checked in, so the build does not need Python. `bublbobl/cpu/z80_ops.h`, the Z80's instructions, is generated from MAME's instruction list `bublbobl/cpu/z80.lst`:

```sh
tools/z80gen.py bublbobl/cpu/z80.lst bublbobl/cpu/z80_ops.h
```

The built-in screensaver image (`DefaultSS444.c`, `DefaultSS555.c`) is made from Bubble Bobble's title screen by `tools/mkdefaultss.py`, the screenshots of this README by `tools/screenshots.sh`, and the menu artwork of pico-bootLoader by `tools/mkartwork.py` from the pictures of `tools/capture_footage.sh`; all take the pictures from your own ROM sets through the host harness. The pictures of the game carousel (`carousel_art.c`) are made from each game's title screen by `tools/carousel_frames.sh` with pico_shared's `tools/mkcarousel.py`, also from your own ROM sets. The picture of the splash screen (`splash_picture.h`) is made from `assets/SplashPicture.png` with pico_shared's `tools/mkpicture8.py`; its cabinet shows the picture of Bubble Bobble from the carousel. The moving picture on the cabinet's monitor is made by the same tool from frames of Bubble Bobble, captured with the host harness. `tools/mkupdateall.py` writes the sets into pico-bootLoader's `updateAll/updateAll.json` from the ROM table, `bublbobl/bb_sets.c`.

### Host test harness

The emulated board in `bublbobl/` is plain C and C++ without Pico dependencies, and also builds for Linux. `hosttest/build.sh` builds `hosttest/bb_host`, which runs a game on a PC, writes frames as PPM (also as the upright or turned view, `--view`) and the sound as WAV, plays the sound commands one by one (`--sndcmds`) with a choice of sound chips (`--sndmask`), writes a checksum of the RAM per frame (`--hash`), or plays it live in a window with SDL2 (`--live`). Built with `DEFS=-DBB_Z80_COUNT=1`, it also counts what each CPU runs. Run it without arguments for its usage; the options are described at the top of `hosttest/bb_host.c`. With `--store`, `bb_host` copies the set into a simulated flash, as a board without PSRAM does, checks the copy against the data built for PSRAM, and runs the game from it.

```sh
hosttest/build.sh
./hosttest/bb_host ~/roms/arcade bublbobl 1200 200 out --wav out/bublbobl.wav
./hosttest/bb_host ~/roms/arcade tokio --live
```

***

## Credits and licence

- pico-bublbobl, and the [pico_shared](https://github.com/PicoPlus-devel/pico_shared) framework it is built on: [Frank Hoedemakers](https://github.com/fhoedemakers), who also maintains the sister projects listed at the top of this README.
- Tokio on the RP2350: Liu Szuping ([szuping](https://github.com/szuping)) ported Tokio to the RP2350 first and shared his port, pico_tokio, with me. His development notes, among them his investigation of the bombs that did not work, were a reference for this emulator, which was written separately.
- bublbobl driver: the MAME project, by Chris Moore and Nicola Salmoria. Taito 68705 interface: David Haywood and Vas Crabb. Z80 CPU core: Juergen Buchmueller and Andrei I. Holub. 6800 family core (the MC6801U4): Aaron Giles. 6805 family core (the MC68705P5): Aaron Giles and Vas Crabb. The SSG of the YM2203: Aaron Giles's ymfm, by way of pico-1943. These parts are under the BSD-3-Clause licence.
- YM2203 FM emulation: MAME's `fm.cpp` (MAME 0.229), by Jarek Burczynski and Tatsuyuki Satoh, by way of pico-robocop2, pico-robocop and pico-1943; GPL-2.0-or-later.
- YM3526 emulation: emu8950, by Mitsutaka Okazaki, with the fast rendering for the RP2040 and RP2350 by Graham Sanderson; MIT licence. By way of pico-robocop and pico-doom.
- See [bublbobl/LICENSE](bublbobl/LICENSE) for which file comes from where.
- The menu, HDMI driver, PSRAM allocator, SD card and controller code in pico_shared are shared with the sister projects. HSTX video driver and I2S audio: [@fliperama86](https://github.com/fliperama86) and [@frenskefrens](https://github.com/fhoedemakers). (S)NES and Wii controller support: [@PaintYourDragon](https://github.com/PaintYourDragon) and [Adafruit](https://www.adafruit.com). Olimex RP2040-PICO-PC support: [DnCraptor](https://github.com/DnCraptor). Pico Computer 3 support: [javavi](https://github.com/javavi).
- The ROM loader, the drawing in bands, the sound on the second core, the tall canvas of the vertical game and the host harness follow pico-robocop2, pico-robocop, pico-system16, pico-tmnt, pico-rastan, pico-contra, pico-ddragon, pico-salamander, pico-1943 and pico-galagino.
- miniz (inflate and CRC32): Rich Geldreich and others; see the licence text in [third_party/miniz/miniz.c](third_party/miniz/miniz.c).
- updateAll, the ROM set installer included in the releases as `updateAll.exe`: [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader/tree/main/updateAll), under the GNU General Public License v3.0, built with miniz and cJSON (MIT licence). Its source is in that repository.

### Use of AI

The emulation core (the board's memory maps, the microcontrollers and their interfaces, the 68705 core, the video, the sound and the graphics decoding), the board glue and the host harness were developed by Frank Hoedemakers with the help of [Anthropic Claude](https://www.anthropic.com/claude) (Opus 5.5).

### Licence

The project is distributed under the GNU General Public License v3.0; see [LICENSE](LICENSE).

Bubble Bobble and Tokio are copyright 1986 Taito Corporation. This project is not affiliated with its rights holders or with the MAME project.
