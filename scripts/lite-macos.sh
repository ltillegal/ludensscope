#!/usr/bin/env bash
#
# Switch the local macOS installation of LudensScope between PRO and LITE.
#
#   scripts/lite-macos.sh            -> LITE: parks the licence in lite-backup/
#   scripts/lite-macos.sh restore    -> puts the parked licence back (PRO)
#
# The app reads the licence once at start-up, so quit the host (or the
# standalone app) and reopen it after running the command.
set -euo pipefail

DIR="${HOME}/Library/Application Support/LudensScope"
BACKUP_DIR="$DIR/lite-backup"

case "${1:-lite}" in
    lite)
        mkdir -p "$DIR" "$BACKUP_DIR"

        # Keep the parked key in one place. A second run must not overwrite a
        # real key with the empty placeholder left by the first run.
        for f in licence.txt legacy.txt licence-machines.txt; do
            if [ -s "$DIR/$f" ]; then
                mv -f "$DIR/$f" "$BACKUP_DIR/$f"
            elif [ -f "$DIR/$f" ]; then
                rm -f "$DIR/$f"
            fi
        done

        # A 0.4.x install is grandfathered back to PRO when theme.txt or
        # curve-presets.json exists and licence.txt is missing. An empty
        # licence.txt blocks that check, so the theme and the saved curves
        # stay where they are while the edition becomes LITE.
        : > "$DIR/licence.txt"

        echo "LudensScope is now LITE. Parked licence: $BACKUP_DIR"
        echo "Quit the host (or the standalone app) and reopen it."
        ;;
    restore)
        if [ ! -s "$BACKUP_DIR/licence.txt" ]; then
            echo "lite-macos.sh: no parked licence in $BACKUP_DIR" >&2
            exit 1
        fi

        rm -f "$DIR/licence.txt"

        for f in licence.txt legacy.txt licence-machines.txt; do
            if [ -f "$BACKUP_DIR/$f" ]; then
                mv -f "$BACKUP_DIR/$f" "$DIR/$f"
            fi
        done

        echo "LudensScope licence restored. Restart the host (or the app)."
        ;;
    *)
        echo "usage: lite-macos.sh [lite|restore]" >&2
        exit 2
        ;;
esac
