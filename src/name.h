// What the app is called, everywhere a person sees it. To rename it, change these two and build.sh's name.
// (The DLL and the app find each other by the Local\DS2Essentials... names, which nobody sees.)
#pragma once
#define APP_NAME "DS2 Essentials"
#define APP_FOLDER L"ds2-essentials"  // in %LOCALAPPDATA%: settings and the log
#define APP_CLASS L"DS2EssentialsApp"    // the app's window: the preset hotkeys count with it in front too
#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif
// In every build of the DLL: how the app tells ours from another mod's xinput1_3.dll.
#define DLL_MARK "[ds2-essentials-dll]"
