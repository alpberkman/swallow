#!/usr/bin/env bash
# Records demo.gif on a hidden display.
# Needs: Xvfb i3 xterm xdotool mpv swallow, and an ffmpeg with x11grab:
#   nix shell nixpkgs#ffmpeg-full -c ./demo.sh [output.gif]

repo=$(dirname "$(realpath "$0")")
out=$(realpath "${1:-demo.gif}")
tmp=$(mktemp -d)
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$tmp"' EXIT

export PATH="$repo:$repo/result/bin:$PATH"
export XDG_RUNTIME_DIR=$tmp MPV_HOME=$tmp
unset I3SOCK WINDOWID
cd "$tmp" || exit 1

# Files used by the demo
echo "PS1='\$ '" > bashrc
printf 'vo=x11\nao=null\nreally-quiet\nloop\n' > mpv.conf
printf 'font pango:monospace 10\nipc-socket %s/i3.sock\ndefault_border pixel 2\n' "$tmp" > i3.conf
ffmpeg -loglevel error -f lavfi -i "mandelbrot=size=640x480:rate=25:end_scale=0.02:maxiter=600" \
    -t 12 -pix_fmt yuv420p video.mp4 || exit 1

# Hidden display with i3
mkfifo display
Xvfb -displayfd 3 -screen 0 1000x800x24 3> display 2> /dev/null &
read -r n < display
export DISPLAY=:$n
i3 -c i3.conf > /dev/null 2>&1 &
sleep 1

term() {
    xterm -fa monospace -fs 11 -bg '#1d1f21' -fg '#c5c8c6' +sb -e "$@" 2> /dev/null &
    sleep 1
}

msg() {
    i3-msg -s "$tmp/i3.sock" "$1" > /dev/null
    sleep 0.2
}

# Layout: prompt | code
#         help   | clock
term bash --rcfile bashrc -i
term bash -c "sed -n '/^void xEmbedWindow/,/^}/p' '$repo/swallow.c'; sleep 99"
msg "split v"
term bash -c 'while :; do printf "\e[H\n   %(%T)T"; sleep 0.5; done'
msg "focus left"
msg "split v"
term bash -c 'swallow -h | head -n 16; sleep 99'
msg "focus up"
xdotool mousemove 999 799

# Record while typing
ffmpeg -loglevel error -f x11grab -draw_mouse 0 -framerate 15 -video_size 1000x800 \
    -i "$DISPLAY" -t 11 raw.mkv &
rec=$!
sleep 1
xdotool type --delay 80 "swallow mpv video.mp4"
xdotool key Return
sleep 4
xdotool key ctrl+q
sleep 1
xdotool type --delay 80 "echo back"
xdotool key Return
wait $rec || exit 1

ffmpeg -loglevel error -y -i raw.mkv -vf "fps=12,scale=800:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=96[p];[b][p]paletteuse=dither=bayer:bayer_scale=4" "$out" &&
    echo "saved $out"
