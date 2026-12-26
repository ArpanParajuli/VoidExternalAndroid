#!/system/bin/sh
# VOID External — stop.sh
# Works with KernelSU, Magisk, APatch, adb root / temporary root or any su:
#   su -c "sh /sdcard/Download/voidextenral/stop.sh"
# or simply: sh /sdcard/Download/voidextenral/stop.sh
# SIGTERM only: the daemon exits the render loop, clears the trampoline active
# flag, restores the original icall slot and exits. Never SIGKILL by default.

DIR=${0%/*}
case "$DIR" in
  */*) ;;
  *) DIR=/sdcard/Download/voidextenral ;;
esac
case "$DIR" in
  /*) ;;
  *) DIR=$(cd "$DIR" 2>/dev/null && pwd) || DIR=/sdcard/Download/voidextenral ;;
esac
SELF="$DIR/${0##*/}"

unset LD_PRELOAD LD_LIBRARY_PATH LD_DEBUG 2>/dev/null

if [ "$(id -u)" != "0" ]; then
  if [ -z "$VOID_NO_ELEVATE" ] && command -v su >/dev/null 2>&1; then
    if [ -f "$SELF" ]; then
      exec su -c "VOID_NO_ELEVATE=1 sh \"$SELF\""
    fi
    exec su -c "sh \"$0\""
  fi
  echo "[void] need root: su -c \"sh $0\""
  exit 1
fi

get_pids() {
  P=$(pidof sys_perf_d 2>/dev/null)
  if [ -z "$P" ]; then
    P=$(ps -A 2>/dev/null | awk '$NF=="sys_perf_d" {printf "%s ", $2}')
  fi
  echo "$P"
}
cleanup_stage() {
  for D in /data/local/tmp /data/local /dev /data/adb /data/misc; do
    rm -f "$D/sys_perf_d" "$D/void_svc" "$D/.perf_k" "$D/.perf_err" 2>/dev/null
  done
}

PIDS=$(get_pids)
if [ -z "$PIDS" ]; then
  cleanup_stage
  echo "[void] not running"
  exit 0
fi

echo "[void] stopping: $PIDS"
kill -TERM $PIDS 2>/dev/null
i=0
while [ -n "$(get_pids)" ] && [ $i -lt 40 ]; do
  sleep 0.1
  i=$((i+1))
done

LEFT=$(get_pids)
if [ -n "$LEFT" ]; then
  echo "[void] still alive: $LEFT (not SIGKILLed; hook slot would stay)"
  if command -v logcat >/dev/null 2>&1; then
    logcat -d -s PerfDaemon PerfHook 2>/dev/null | tail -n 8
  fi
  exit 1
fi

cleanup_stage
echo "[void] stopped; hook slot restored"
if command -v logcat >/dev/null 2>&1; then
  logcat -d -s PerfHook 2>/dev/null | tail -n 2
fi
exit 0
