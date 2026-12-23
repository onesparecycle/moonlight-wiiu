// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// No I/O. Only explicit actions can navigate away or change a setting.
// Keep the two lines in each step independent to avoid truncating instructions
// on the handheld. tests/menu/help_flows.h renders all topics and variants.
enum HelpTopic {
    H_START, H_NET, H_HOST, H_PAIR, H_VIDEO, H_CONTROLS, H_TEST,
    H_WINDOWS, H_MAC, H_DSU, H_TOUCH, H_SOUND, H_SD, H_STEAM, H_COUNT
};
enum { HELP_ROWS=7 };
_Static_assert(H_COUNT==HELP_ROWS*2,"Two pages of help topics");

typedef struct {
    const char *name, *action;
} HelpCard;

static const HelpCard help_cards[H_COUNT]={
    [H_START]={"Start here","Find PC"},
    [H_NET]={"Wii U network","Find PC"},
    [H_HOST]={"Find my PC","Enter IP"},
    [H_PAIR]={"Pairing","Home"},
    [H_VIDEO]={"No picture","Video settings"},
    [H_CONTROLS]={"Game controls","Input route"},
    [H_TEST]={"Local pad test","Test buttons"},
    [H_WINDOWS]={"Windows pad","Input route"},
    [H_MAC]={"Mac pad","Input route"},
    [H_DSU]={"Switch / DSU","Input route"},
    [H_TOUCH]={"Touch input","Touch settings"},
    [H_SOUND]={"No sound","Audio settings"},
    [H_SD]={"SD card","SD logging"},
    [H_STEAM]={"Steam","Home"}
};

typedef struct {
    const char *heading;
    const char *step[3][2];
} HelpSteps;

static const HelpSteps help_steps[H_COUNT]={
    [H_START]={"Your first stream",{
        {"Open WarpU (.wuhb) from the Wii U Menu","in Aroma. Use the same router for both."},
        {"On your PC or Mac, run WarpU Setup.","Install Sunshine and keep it running."},
        {"Choose Find PC, pick your computer","and press A. Enter the PIN in Sunshine."}
    }},
    [H_NET]={"Local check passed",{
        {"This Wii U has an address and can open","a network socket. The PC may still be offline."},
        {"Run Sunshine on a computer connected","to the same router. Avoid guest Wi-Fi."},
        {"Choose Find PC. If the list stays empty,","press Y and enter the computer's IP address."}
    }},
    [H_HOST]={"Computer missing?",{
        {"Open WarpU Setup on the computer.","Find its local IPv4 address under Pair."},
        {"Start Sunshine. Allow it on your private","network in the computer's firewall."},
        {"Press A. Type only the computer's IP,","without a port number or https://."}
    }},
    [H_PAIR]={"Get a fresh PIN",{
        {"On the computer, open Sunshine at","https://localhost:47990 and sign in."},
        {"In WarpU, go Home and press A to connect.","If asked, press A again for a new PIN."},
        {"On the computer, choose PIN in Sunshine.","Enter those four digits within 60 seconds."}
    }},
    [H_VIDEO]={"Try a simple scene",{
        {"On the PC, unlock the desktop and leave","one screen on. Close protected video."},
        {"In WarpU, connect and press X on Home.","Select Desktop, then press A to play."},
        {"Try 854 x 480, 30 fps and 2500 kbps.","Use H.264 and turn off HDR on the PC."}
    }},
    [H_CONTROLS]={"Menu works, game does not?",{
        {"Choose Local pad test in this list to check","that WarpU sees the buttons you press."},
        {"For ordinary games, use Direct. Enable","controllers in Sunshine under Input."},
        {"Press R for Windows pad or Mac pad.","For Lichii, read Switch / DSU instead."}
    }},
    [H_TEST]={"Does WarpU see a press?",{
        {"Choose Test buttons, then press A, X or Y.","Try a shoulder button or the D-pad."},
        {"Tap inside the test area with the stylus.","Each new tap should move the target."},
        {"This checks local menu input only.","The game needs its own controller setup."}
    }},
    [H_WINDOWS]={"Test Windows input",{
        {"Stream Desktop with Direct selected.","On the PC, press Win + R and run joy.cpl."},
        {"Open the virtual pad's Properties. Press A.","If it responds, check player 1 in the game."},
        {"No pad? In Sunshine, check Virtual HID","or a compatible ViGEmBus driver."}
    }},
    [H_MAC]={"Test Mac input",{
        {"Use Direct and a Sunshine version with","Mac controller support. Open WarpU Setup."},
        {"Allow Virtual HID Broker in Privacy & Security.","Activate its license on this Mac."},
        {"Test a pad in Virtual HID Control. Remove","the test pad before streaming Desktop."}
    }},
    [H_DSU]={"For Switch games",{
        {"Use a private home network. On paired","Home, press Right for the Switch library."},
        {"Press Y for setup. Set Lichii's DSU server","to this Wii U's address, port 26760, pad 0."},
        {"Start a game. Press L + R + Plus and look","for DSU subscribed. Check player 1 in Lichii."}
    }},
    [H_TOUCH]={"Where does the tap go?",{
        {"Check taps with Local pad test. For a PC","cursor, use Direct under Input route."},
        {"Choose Pointer to click under the stylus.","Touchpad moves the mouse by dragging."},
        {"Use Touchscreen if the host supports it.","For Switch touch, use the DSU route."}
    }},
    [H_SOUND]={"Hear the computer here",{
        {"Turn up the GamePad volume. In play,","press L + R + Plus and check Volume."},
        {"Play music on the PC. In Sunshine enable","audio streaming. Check the output device."},
        {"On Mac, allow Screen & System Audio","Recording for Sunshine, then reopen it."}
    }},
    [H_SD]={"Keep your pairing safe",{
        {"Exit WarpU. Back up wiiu/apps/warpu/","on your computer, including the keys folder."},
        {"Check the SD lock tab and free space.","Move old log files to your computer."},
        {"Use warpu.conf in the app folder. Choose","Summary logs to save space. Save with -."}
    }},
    [H_STEAM]={"Steam Remote Play",{
        {"Enable Remote Play in Steam. Keep the PC","unlocked on the same home network."},
        {"Use steam-pair on the computer. Copy its","pairing file privately to WarpU's keys folder."},
        {"For an easier start, run Sunshine instead.","Choose its profile and stream Desktop."}
    }}
};

// These title IDs select the return path. They do not prove which loader
// the user installed, or that it caused the local socket check to fail.
static const HelpSteps help_start_hbl={"Your first stream",{
    {"Open WarpU (.rpx) in Homebrew Launcher.","Use the same router for both devices."},
    {"On your PC or Mac, run WarpU Setup.","Install Sunshine and keep it running."},
    {"Choose Find PC, pick your computer","and press A. Enter the PIN in Sunshine."}
}};
static const HelpSteps help_socket_hbl={"Socket unavailable",{
    {"WarpU could not open a local connection.","Press X to check again. If it fails, exit."},
    {"Try Homebrew Launcher via Mii Maker.","If set up, select WarpU there (.rpx)."},
    {"Still stuck? Test Internet in System Settings.","Reopen WarpU and check here with X."}
}};
static const HelpSteps help_no_ip={"No IP address",{
    {"Check the Ethernet cable and USB adapter","or connect the Wii U to your home Wi-Fi."},
    {"Press X to check again. If still offline, exit","and open System Settings, then Internet."},
    {"Run a connection test. Reopen WarpU","and press X here to check again."}
}};
static const HelpSteps help_socket={"Socket unavailable",{
    {"WarpU could not open a local connection.","Exit WarpU and boot the Wii U into Aroma."},
    {"Keep one WarpU .wuhb on the SD card in","wiiu/apps/warpu/. Use the Wii U Menu icon."},
    {"Still stuck? Test Internet in System Settings.","Relaunch WarpU and check here with X."}
}};
static const HelpSteps help_linklocal={"Link-local address",{
    {"This Wii U has a 169.254 address. It may","have missed a reply from your router."},
    {"Check the USB adapter and Ethernet cable","or reconnect to your home Wi-Fi."},
    {"Allow the router to assign an IP address.","Wait a moment, then press X to check."}
}};
static const HelpSteps help_self={"That is your Wii U address",{
    {"WarpU is trying to reach this console.","It needs the computer's address instead."},
    {"Open WarpU Setup on the PC or Mac.","Find its local IPv4 address under Pair."},
    {"Choose Edit address. Enter those numbers","and press A. Keep Sunshine running."}
}};
static const HelpSteps help_viewonly={"View only is on",{
    {"This profile sends no buttons or touches.","Choose Input route and select Direct."},
    {"Press A to apply. Start Desktop and test","again. Save with - on Home if it works."},
    {"Still stuck? Press R here for Windows pad","or Mac pad. Use Switch / DSU for Lichii."}
}};
static const HelpSteps help_disabled={"GamePad input is off",{
    {"WarpU can read the menu buttons, but","this profile blocks the GamePad in games."},
    {"Choose Enable pad to use the GamePad.","In Direct mode it will take player one."},
    {"Keep this change with Minus on Home.","Your input route will stay the same."}
}};
