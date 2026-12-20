#!/bin/sh
# QNX CIC High. Read-only. No diagnostic requests and no writes to the car.
base=${0%/*}
[ "$base" != "$0" ] || base=.
device=/dev/eeprom/Coding/Cod_Master/Telefon_Telematik_Online
cmp=/mnt/EFS_RO/opt/bin/cmp
slog=/bin/sloginfo
echo "TDA passive v1 - historical evidence only"
if [ -r "$device" ] && [ -x "$cmp" ] && [ -r "$base/ref80.bin" ]; then
  # cmp uses 1-based positions and octal values. Never print the block.
  "$cmp" -l "$device" "$base/ref80.bin" 2>/dev/null | (
    val=unknown
    while read -r pos byte ref rest; do
      if [ "$pos" = 35 ]; then
        case "$byte" in
          ''|*[!0-7]*) break ;;
          *) val=$(( 8#$byte & 15 )) ;;
        esac
        break
      fi
    done
    case "$val" in
      0|2) pair=F3/F2 ;;
      1|3|4|5|6) pair=F0/F0 ;;
      *) pair=unknown ;;
    esac
    echo "coding candidate group=$val functional=$pair physical=registry-dependent"
  )
else
  echo "coding unavailable"
fi
if [ ! -x "$slog" ]; then echo "sloginfo unavailable"; exit 1; fi
( "$slog" && echo TDA_SCAN_END ) | (
  ok=0
  while IFS= read -r row; do
    case "$row" in
      TDA_SCAN_END) ok=1 ;;
      *"LogDev 06"[fF][02]" CONNECTED"*) key=${row##*LogDev }; echo "LogDev ${key%% *} CONNECTED" ;;
      *"LogDev 06"[fF][02]" DISCONNECTED"*) key=${row##*LogDev }; echo "LogDev ${key%% *} DISCONNECTED" ;;
      *"TDA: InstId: 0x"[fF][02]", use TAS: "[01]*) key=${row#*TDA: InstId: 0x}; mode=${key#*, use TAS: }; echo "TDA instance=${key%%,*} TAS=${mode%"${mode#?}"}" ;;
      *"TDA: diagResponse from TGT 0x12"*) echo "TDA response target 12" ;;
      *"TDA: neg./unkn. response from TAS"*) echo "TDA negative or unknown reply" ;;
      *"Msg to "[fF]0" dropped GW Disabled"*) echo "F0 dropped GW disabled" ;;
      *"Error: Couldn't send MostMessageToClient"*) echo "MOST client send failure (uncorrelated)" ;;
    esac
  done
  echo "slog_completed=$ok"
  [ "$ok" = 1 ]
)
