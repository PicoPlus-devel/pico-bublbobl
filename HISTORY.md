# History of changes

## v0.2

- **Adafruit Fruit Jam Touch Deck.** The games now run on an Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor, with sound from the speaker or the headphone jack of the Fruit Jam. *Tate mode* works with the Fruit Jam turned on its side. See [Fruit Jam Touch Deck](https://github.com/PicoPlus-devel/pico-bublbobl#fruit-jam-touch-deck) in the readme.
- **USB controllers.** A USB controller that briefly stopped responding stayed unresponsive until it was plugged in again. It now recovers by itself.
- **Button layout.** A NES controller now blows bubbles (Tokio: shoots) with B and jumps (Tokio: drops a bomb) with A. Controllers with four face buttons follow the new *Button Layout* setting, as in pico-infonesPlus. NES, the default, blows bubbles with the bottom button and jumps with the right one. SNES blows bubbles with Y and jumps with B. Rapid fire follows the bubble button and is now called *Rapid Fire on B*.
- **Volume.** *Fruit Jam Volume Control* in the settings menu is now called *Volume* and also sets the level of the Feather RP2350 with the TLV320DAC3100 and the audio jack of the Olimex RP2040-PICO-PC. A short tune plays while it is selected, so you can hear the level.
- **Game list.** The game played last no longer starts by itself after ten seconds: the list waits until you choose a game.

## v0.1

- First release: *Bubble Bobble* and *Tokio*, from MAME's ROM sets, with music and sound effects. With both games on the SD card, a carousel at the start shows them, with the title screen of each game; in pico-bootLoader's attract mode it moves to the game that is about to start.
- Two players, each with a controller.
- *Tokio* is shown upright, or full screen for a monitor turned on its side with the *Tate mode* setting.
- The DIP switches can be changed in the settings menu. Saving a change restarts the game.
- Boards without PSRAM, such as the Raspberry Pi Pico 2, run the games from flash. The first time a game starts, its data is copied into the board's flash, with a progress screen, and the board restarts into the game. Later starts take a fraction of a second. The flash holds one game at a time.
- The games also run from [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), including its attract mode.
