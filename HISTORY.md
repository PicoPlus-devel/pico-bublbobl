# History of changes

## v0.1

- First release: *Bubble Bobble* and *Tokio*, from MAME's ROM sets, with music and sound effects. With both games on the SD card, a carousel at the start shows them, with the title screen of each game; in pico-bootLoader's attract mode it moves to the game that is about to start.
- Two players, each with a controller.
- *Tokio* is shown upright, or full screen for a monitor turned on its side with the *Tate mode* setting.
- The DIP switches can be changed in the settings menu. Saving a change restarts the game.
- Boards without PSRAM, such as the Raspberry Pi Pico 2, run the games from flash. The first time a game starts, its data is copied into the board's flash, with a progress screen, and the board restarts into the game. Later starts take a fraction of a second. The flash holds one game at a time.
- The games also run from [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), including its attract mode.
