# DS2 Essentials

Small mods for **Dark Souls II** on PC, for playing **offline**. One app, nothing else to install.

> [!WARNING]
> **Don't play online with it.** Playing online with mods can get you banned. The game is kept offline from the start, as long
> as "Game starts offline" is on. To play online, press **Remove** first.

**[Download the latest version](../../releases/latest)** (the zip whose name starts with "Download")

<img src="docs/window.png" width="520" alt="The DS2 Essentials window: both games with Install or Remove, a switch for each mod, the look presets and the stick deadzone">

Works with:

- Scholar of the First Sin, version 1.03 (the latest)
- the original Dark Souls II, version 1.12 (the latest)

Any other version is left alone.

## What it does

Install puts all of these in the game, and each can be turned on or off in the app:

- **Baby jump fix**: a sprinting jump no longer comes out short at random.
- **Startup logos** are skipped.
- **The game starts offline**, while Steam stays online.
- **Faster menu**: the title screen goes on to the main menu by itself, without waiting for a button.
- **No double-click** (mouse): the game waits after each click to see if a second one comes. With this on, a click counts
  at once.
- **Borderless window**: with the game set to windowed in its own options, its window fills the screen without a title bar or
  edges, so you can switch to other windows at once. Any resolution works, and your screen's own is the sharpest. A picture of
  another shape keeps it, with black bars. Full screen stays as it is.
- **Look presets**: save a character's look and put it back on a new character, see below.
- **Stick deadzone** (controller only): takes away the game's large dead zone, so small stick movements count. If you already
  set a deadzone somewhere else, such as in Steam's controller settings, keep only one of the two.

**If you play with the mouse:** double clicks do nothing while "No double-click" is on. Give the strong attack, and anything
else you had on a double click, its own key in the game's key settings, or turn this off.

### Look presets

For anyone who starts over a lot. Hold the left stick down (L3) and press a button, or use the keyboard:

| Where | Controller | Keyboard | |
| --- | --- | --- | --- |
| Character creation | L3+X | F1 | saves the look you see |
| Character creation | L3+Y | F2 | loads the chosen preset, gender included; class and gift stay as they are |
| While playing | | hold F1 for a second | saves the look of the character you're playing |

Every save is a preset of its own, and becomes the chosen one. In the app you can choose another, rename them and delete them.
**Overwrite** puts the look your character has in the game now in the chosen preset's place and keeps its name; the old look goes to the
Recycle Bin. Both games share them. Turned off, all these hotkeys are off too. If you had presets in DS2 Freecam, they're copied over the first time.

**Import** and **Export** read and write `.ds2cp` files, the presets of the [Shopping Mod](https://www.nexusmods.com/darksouls2/mods/917) for
Scholar by \_DTG\_, so looks shared for it work here, in both games, and yours work there. Only the game can turn such a file's face sliders into
a face and back: an imported preset is made ready the first time you load it, and a preset can be exported once the game has run with this
version, in character creation or playing a character.

The hotkeys also work while the app's window is in front, so you can choose a preset there and load it without going back to the game.

Nothing shows in the game when you save: the app's list shows the new preset. After loading a look of the other gender, wait about two
seconds before you change it by hand, or the change can be undone.

## How to use it

1. Unzip everything, keep the folder `DS2 Essentials mods` next to the app, and open `DS2 Essentials.exe`. It finds the games by itself; if not, press **Find...**
2. Press **Install** next to your game, and start the game.

The window can be closed: the mods keep working without it. To undo everything, press **Remove**.

**Updates:** when it opens, the app asks GitHub whether a newer version is out, and sends nothing about you or your games. If there
is one, an **Update app** button appears. Press it with the game closed, and the app updates itself and the games it's installed in.
Nothing is downloaded until you press it, and without internet the app works as usual.

Windows may say "Windows protected your PC", because the app isn't signed. Press **More info**, then **Run anyway**, if you trust
where you got it.

It adds one file to the game's folder, `xinput1_3.dll`. Other mods that use that same file (Durazno, DS2 Freecam) can't be on at
the same time: the app keeps theirs aside, and Remove puts it back.

On Linux (Proton), add this launch option: `WINEDLLOVERRIDES="xinput1_3=n,b" %command%`

Something wrong? The log is `%LOCALAPPDATA%\ds2-essentials\log.txt`.

## Building it

On Linux, with bash and [uv](https://docs.astral.sh/uv/): `APP_VERSION=1.3.0 ./build.sh`. It leaves the app, its folder of mods and the
zips in `dist`. The same version always gives the same files, byte for byte, so anyone can compare them with a release (the zips
themselves differ, as they hold the time).
To release a version, change `VERSION` and `RELEASE_NOTES.md`: GitHub then builds and publishes it, and the app finds it there.
`tests/run.sh` runs the quick checks. `tests/standin` checks the mods inside the code of your own copy of the game, under Wine.

## Thanks

- B3LYP and pseudostripy for the Baby Jump fix, and r3sus for the logo skip
  ([Scholar](https://github.com/pseudostripy/bbj_mod_sotfs), [original game](https://github.com/pseudostripy/bbj_mod))
- Shilkey (borgCode) for the faster menu and the double-click mod in [SilkySouls2](https://github.com/borgCode/SilkySouls2)
- reeleese for [DS2 Photo Mode](https://github.com/reeleese/DS2-Photo-Mode), which this is partly built on
- KrossX for [Durazno](https://github.com/KrossX/Durazno), whose way of handling the deadzone the stick deadzone follows (none of its
  code is used)
- adamk33n3r for [GoBorderless](https://github.com/adamk33n3r/GoBorderless), which the borderless window takes after (none of its
  code is used)
- \_DTG\_ for the [Shopping Mod](https://www.nexusmods.com/darksouls2/mods/917), whose `.ds2cp` preset files the app can import and
  export (none of its code is used)

Made with Claude by Anthropic. Apache License 2.0 (`LICENSE.txt`); the others' licences are in `NOTICE.txt` and `third_party`, and
behind the Credits button in the app.
