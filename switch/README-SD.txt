Star Roll Trilogy - Mario Party 1, 2 and 3 (N64) in one, for Nintendo Switch homebrew
=====================================================================================

Star Roll Trilogy is n64hub's Mario Party Trinity: Recompiled on the Switch: Mario Party 3's party with Mario Party 1's
and 2's boards and minigames, all three games recompiled natively into one program, drawn by RT64 with the Switch's
Vulkan driver (NVK). The other games' minigames are played by their own code, run in the same program.

Requirements
- A Switch running custom firmware (Atmosphere).
- Your own USA ROMs of all three games: .z64, .n64 or .v64, any names. SHA-1 of each .z64:
  Mario Party (USA)   1159bd56730094bfc71be30113e1cfc8bacf34f3
  Mario Party 2 (USA) 166eda1c05670d337e2c3f15a5db528ae1e5d6e3
  Mario Party 3 (USA) 6beb80ff822b96bcf85dcdb512e8b2b7969d8259
  Other regions are not accepted (a European Mario Party 3 beside them only adds its languages).

Install
1. Extract the zip to the root of your SD card (this creates sd:/switch/starrolltrilogy/).
2. Copy the three ROMs to sd:/switch/starrolltrilogy/ (beside starrolltrilogy.nro).
3. Open the Homebrew Menu in TITLE MODE: hold R while opening any installed game, then pick
   Star Roll Trilogy. From the Album (applet mode) there is too little memory, and the
   port will close with a message. A HOME menu forwarder (NSP) avoids holding R.
4. At start each ROM in the folder is recognised by its contents and a copy is kept, so later launches
   go straight into the game. With a ROM missing, the launcher opens and says which. To see the
   launcher again, put SHOW_LAUNCHER=1 in sd:/switch/starrolltrilogy/env.txt.

Controls (Nintendo Switch Online's N64 layout)
- A = A, B = B (by their printed letters), ZL = Z, L = L, R = R, + = Start.
- Left stick = Control Stick, right stick = C buttons, D-pad = D-pad.
- X = C-Down, Y = C-Left; hold ZR for the four C buttons on X, A, B, Y (C-Up, C-Right,
  C-Down, C-Left), as in Nintendo Switch Online.
- - opens the port's menu (graphics, sound, controls); there A accepts and B goes back.
- The original GameCube controller (Nintendo's adapter) works too: Z = Z, L = L, R = R,
  C stick = C buttons. Its rumble works as on the GameCube.
- Up to 4 players: Pro Controllers, Joy-Con pairs or single Joy-Con, GameCube controllers.
  The system's controller screen (four players) opens by itself in game when a controller
  connects or disconnects, or when Joy-Con come off or go onto the console, and from
  - > Controls > Connect Controllers. Four players can play in handheld mode too, with the
  Joy-Con off the console; putting the Joy-Con back on gives the one-player screen.
- Nintendo Switch Online's N64 controller is supported (untested: C buttons on its C buttons,
  Z on ZL or ZR).
- A single Joy-Con held sideways, as in Nintendo Switch Online: the stick is the Control Stick,
  the button on the right is A, the bottom one B, the top one C-Down, the left one C-Left,
  SL = Z, SR = R. Hold - (left Joy-Con) or + (right Joy-Con) and press: the face buttons for the
  four C buttons, L/R for Start, ZL/ZR for the port's menu, the stick for Z. A click of the
  stick alone fast-forwards.
- Fast-forward: press the right stick (R3), or the stick of a single Joy-Con.
- Change the buttons in the port's menu (- > Controls).

Graphics
- Defaults on Switch: the screen's native resolution (Auto: 720p handheld, 1080p docked, each
  mode with its own setting), no anti-aliasing, the game's own 30 frames a second.
  - > Graphics can interpolate to 60 fps (Framerate: Display), which costs more and may slow
  the game down.
- 16:9 widescreen (Aspect Ratio: Expand) is on by default, as in the PC version.
- Character Models (- > General) starts at Original on Switch: the models each scene picks, as
  on the console, which keeps the minigames steady docked (as in Star Roll). High Detail draws
  the detailed ones everywhere, at some cost in the minigames.
- The first time a scene appears it may pause briefly while its shaders compile. Compiled
  shaders are kept in sd:/switch/starrolltrilogy/cache/, so later runs skip the pause.
- Faster GPU in Handheld (on by default): see below. Turn it off to save battery.
- HD textures: put RT64 texture packs (a folder with rt64.json, or a .rtz/.zip) in
  sd:/switch/starrolltrilogy/textures/. - > Graphics > HD Textures: Docked Only (default),
  Always or Off.
- The CPU runs at 1785 MHz while the game runs. In handheld mode the GPU runs at 460.8 MHz
  on the battery and at 768 MHz (the speed it has docked) on a charger; both go back to
  normal when the game closes. Turn it off in - > Graphics > Faster GPU in Handheld.
- Resolution: 1080p docked, 720p handheld. Framerate Auto (default): the steadiest rate for
  the dock, the charger or the battery; for now the game's own 30 fps in all three, rock
  steady. Display gives 60 fps (smoother, but it still drops on the boards).

Files
- Saves (EEPROM): sd:/switch/starrolltrilogy/saves/. Each launch keeps a copy of every
  save that changed in saves/backups/ (the last 5; .1 is the newest).
- Settings: the .json files beside the .nro (graphics.json, controls.json, ...). Delete one to
  go back to its defaults.
- Log: log.txt beside the .nro, and the last runs' logs in logs/. If the game closes with an
  error, include the newest file in sd:/atmosphere/crash_reports with a bug report.
- Video capture (hold Capture) works when the port runs as a title (NSP forwarder);
  - > Graphics > Video Capture turns it off.

Languages
- English by default. Put the European Mario Party 3 ROM (Mario Party 3 (Europe) (En,Fr,De,Es))
  beside the others too, and - > General > Language offers German, French and Spanish for Mario
  Party 3's text: Auto (default) follows the console's language. Mario Party 1's and 2's minigames
  and boards stay in English, as do pictures with words.

General options
- Startup Logos (Original by default; Skip goes from the boot straight to the title screen,
  without the logos and the opening movie). The game's other skips are beside it.
- Check for Updates (on by default): at start, asks GitHub for a newer release and says so.
- Trinity's own options are on the Graphics tab: See-Through Models, Mini-Game Room Pictures,
  Costumes on Boards and Costumes in Minigames.

Not on Switch: mods with code (homebrew cannot run new code), online play, Rewind and save
states (the PC version's; they need the PC's coroutines), the file dialogs (the ROM is found
beside the .nro).

Licenses: licenses/. Mario Party is a trademark of Nintendo. This project is not affiliated
with or endorsed by Nintendo and contains no game data.
