# swallow

Runs a command and embeds its window in your terminal or any window. X11 only.

Unlike [devour](https://github.com/salman-abedin/devour), which hides the terminal and lets the new window take its place, swallow puts the window inside the terminal, so your layout doesn't change.

![demo](demo.gif)

## Usage

```
usage: swallow [options] command [args...]

Run command and embed its window in the focused window.
Ctrl+q closes the embedded window, use -q to change the key.

options:
  -w, --window-id <id>  embed in this window instead of the focused one
  -k, --kill            close the host window when the command's window closes
  -q, --quit-key <key>  key that closes the embedded window, e.g. ctrl+shift+q
                        modifiers: ctrl, shift, alt, super; key names as in xev
  -t, --timeout <sec>   how long to wait for the command's window, default 1
  -h, --help            show this help

Options go before the command, everything after it is passed on to it.

disclaimer: the first new window is embedded, even if another program opened it.

example: swallow -k mpv video.mp4
```

Build with make (needs libX11) or nix:

```sh
make
# or
nix build
```

## Shell integration

To always run some apps through swallow, add this to `~/.bashrc`:

```sh
SWALLOW_APPS=(mpv feh zathura)
source /path/to/swallow/shell-integration.sh
```

Then `mpv video.mp4` runs `swallow mpv video.mp4`. Use `command mpv` to skip it.

## Disclaimer
I would say this project was 50% GenAI and 50% me. It really helped while exploring the solution space. This is actually the 4th version. I have previously tried hiding the terminal (breaks the layout) and starting all the terminals in a Xephyr window with a custom kiosk WM (too slow). Once the X11 API functions were found by GenAI it was already done halfway and I cleaned it and added the rest.

## Fun fact
There is no easy way to discern what the window id of a program will be. My best solution was to wait and assume that the first opened window was opened by swallow. Unfortunately you cannot trust the pid to get a handle on a program because some use systemd, some fork and the original process dies, some send signals to daemons which open the window.
