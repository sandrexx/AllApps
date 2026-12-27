# All Apps

An app for the Radtel RT-950 Pro with the CEC Dock firmware by KD8CEC. It shows every installed app as a small tile with its
name, 20 on one screen. Pick one with the arrows or the knob and press OK to open it.

**Open it with one key:** press # twice inside All Apps and PF1 opens it from the main screen. It replaces what PF1 did
(usually Band Up); change it back in Setup > Keys > PF1.

- Alphabetical order, new apps appear by themselves
- More than 20 apps: * shows the next page
- The app you opened last is already picked
- It never transmits and it changes no app and no channel

When an app ends the radio goes to its main screen (or to its Apps list, if All Apps was opened there): press PF1 on the main
screen to see the grid again.

The first start after an install, update or removal makes the list and takes a few seconds; then it opens in less than a second.

## Build

Needs the CEC Dock SDK (https://github.com/phdlee/RT950-DockSDK) and the Arm GNU toolchain. Set the path of the SDK in the last
line of the `Makefile`, then run `make`: the package is `build/allapps.cpk`. `make EXTRA_CFLAGS=-DITA` builds it with Italian texts.

## For skin authors

At every start of an app All Apps writes its data area: magic 0x32504141 at offset 0 and a counter at offset 28. A skin that sees a
new counter when its main screen comes back may open All Apps again with `dk->launch("All Apps", 0, 0)`. For a start from the
radio's Apps list see `from_list()` in `main.c`.

## Licence

GNU General Public License version 3, see `LICENSE`.

IZ8UYT Sandro
