# swallow

Runs a command and embeds its window in your terminal. X11 only.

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
nix build
```

To always run some apps through swallow, add this to `~/.bashrc`:

```sh
SWALLOW_APPS=(mpv feh zathura)
source /path/to/swallow/shell-integration.sh
```

Then `mpv video.mp4` runs `swallow mpv video.mp4`. Use `command mpv` to skip it.
