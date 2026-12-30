#!/bin/bash
# PORTMASTER: eattheearth.zip, Eat the Earth.sh

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
GAMEDIR="$SCRIPT_DIR/eattheearth"

if [ -f "$controlfolder/control.txt" ]; then
  source "$controlfolder/control.txt"
  [ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
  get_controls
  [ -n "$directory" ] && [ -d "/$directory/ports/eattheearth" ] && GAMEDIR="/$directory/ports/eattheearth"
fi

cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

export PORTMASTER=1
export SDL_GAMECONTROLLERCONFIG="${sdl_controllerconfig:-$SDL_GAMECONTROLLERCONFIG}"
export SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0

if [ -x "$GAMEDIR/eattheearth.aarch64" ]; then
  BIN="$GAMEDIR/eattheearth.aarch64"
else
  chmod +x "$GAMEDIR/eattheearth.aarch64" 2>/dev/null
  BIN="$GAMEDIR/eattheearth.aarch64"
fi

command -v pm_platform_helper >/dev/null 2>&1 && pm_platform_helper "$BIN"
"$BIN"
command -v pm_finish >/dev/null 2>&1 && pm_finish
