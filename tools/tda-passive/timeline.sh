#!/bin/sh
# Read one historical slog snapshot. Never export raw messages.
slog=/bin/sloginfo
[ -x "$slog" ] || { echo "slog unavailable"; exit 1; }
echo "TDA timeline v1 historical"
( "$slog" && echo TDA_SCAN_END ) | (
  n=0
  hits=0
  ok=0
  while IFS= read -r row; do
    n=$((n+1))
    case "$row" in
      TDA_SCAN_END) ok=1; break ;;
      *"LogDev 06"[fF]2" DISCONNECTED"*) tag=f2_disconnected ;;
      *"LogDev 06"[fF]2" CONNECTED"*) tag=f2_connected ;;
      *"TDA: InstId: 0x"[fF]2", use TAS: 0"*) tag=f2_selected_tas0 ;;
      *"TDA: InstId:"*) tag=other_or_unknown_selection ;;
      *"TDA: diagReqPhysical:"*"send OK"*) tag=physical_local_send_ok ;;
      *"TDA: DiagnosisChannel received"*) tag=channel_activity ;;
      *"TDA: diagResponse from TGT 0x12"*) tag=request_target_12 ;;
      *"TDA: neg./unkn. response"*) tag=negative_or_unknown ;;
      *"TDA: no response from control unit"*) tag=timeout ;;
      *"TDA: message execution denied"*) tag=denied ;;
      *"TDA: got an answer from ECU"*) tag=ecu_answer_trace ;;
      *) continue ;;
    esac
    hits=$((hits+1))
    echo "$n $tag"
  done
  echo "slog_completed=$ok matches=$hits"
  [ "$ok" = 1 ]
)
