# Runs SWALLOW_APPS through swallow in an interactive shell.
# Add to ~/.bashrc:
#   SWALLOW_APPS=(kate gimp mpv feh zathura)
#   SWALLOW_FLAGS="-q ctrl+shift+q"   # optional
#   source /path/to/swallow/shell-integration.sh
#
# Bash checks functions before $PATH, so this shadows each app for
# interactive use only. Use `command kate` to reach the real binary.

for _swallow_app in "${SWALLOW_APPS[@]}"; do
    eval "${_swallow_app}() { swallow $SWALLOW_FLAGS \"$_swallow_app\" \"\$@\"; }"
done
unset _swallow_app
