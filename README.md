# DS2 Essentials

Small mods for **Dark Souls II** on PC, for playing **offline**. One app, nothing else to install.

> [!WARNING]
> **Don't play online with it.** Playing online with mods can get you banned. The game is kept offline from the start, as long
> as "Game starts offline" is on. To play online, press **Remove** first.

**[Download the latest version](../../releases/latest)**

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
- **Stick deadzone** (controller only): takes away the game's large dead zone, so small stick movements count. It's off until you turn it on.

**If you play with the mouse:** double clicks do nothing while "No double-click" is on. Give the strong attack, and anything
else you had on a double click, its own key in the game's key settings, or turn this off.

## How to use it

1. Unzip, and open `DS2 Essentials.exe`. It finds the games by itself; if not, press **Find...**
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

On Linux, with bash and [uv](https://docs.astral.sh/uv/): `APP_VERSION=1.0.2 ./build.sh`. It leaves the app and the zip in `dist`.
To release a version, change `VERSION` and `RELEASE_NOTES.md`: GitHub then builds and publishes it, and the app finds it there.
`tests/run.sh` runs the quick checks. `tests/standin` checks the mods inside the code of your own copy of the game, under Wine.

## Thanks

- B3LYP and pseudostripy for the Baby Jump fix, and r3sus for the logo skip
  ([Scholar](https://github.com/pseudostripy/bbj_mod_sotfs), [original game](https://github.com/pseudostripy/bbj_mod))
- Shilkey (borgCode) for the faster menu and the double-click mod in [SilkySouls2](https://github.com/borgCode/SilkySouls2)
- reeleese for [DS2 Photo Mode](https://github.com/reeleese/DS2-Photo-Mode), which this is partly built on

Made with Claude by Anthropic. Apache License 2.0 (`LICENSE.txt`); the others' licences are in `NOTICE.txt` and `third_party`, and
behind the Credits button in the app.
