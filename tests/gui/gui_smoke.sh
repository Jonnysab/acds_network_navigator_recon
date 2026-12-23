#!/bin/sh
# GUI smoke test for the AI tool socket, using a throwaway HOME, a local web server and the fake AI command.
# Needs: xvfb-run or Xvfb, python3, the built ./acds_browser_v16 and the cred_cli helper (built here). Nothing touches your real profile.
set -u
cd "$(dirname "$0")/../.."
ROOT=$PWD; T=$(mktemp -d); H=$T/home; mkdir -p $H/.config/acds_browser $H/.config/acds_voice $H/.local/share/acds_browser $T/run; chmod 700 $T/run
PORT=${PORT:-8099}; D=${GUI_DISPLAY:-:97}
cc -O1 -Wall -I. $(pkg-config --cflags glib-2.0 gio-2.0 json-glib-1.0 openssl zlib) tests/gui/cred_cli.c acds_cred.c acds_vault.c -o $T/cred_cli $(pkg-config --libs glib-2.0 gio-2.0 json-glib-1.0 openssl zlib) -lm 2>$T/cc.log || { echo "cred_cli build failed"; cat $T/cc.log; exit 2; }
$T/cred_cli $H/.local/share/acds_browser/logins.acdsl "correct horse battery" localhost alice@example.com 'S3cret!pw#1' >/dev/null || exit 2
printf '[ai]\nautostart=true\nsocket=true\n' > $H/.config/acds_browser/ai.conf
printf '[localhost]\nai=2\nai_login=true\nlogin=1\n' > $H/.config/acds_browser/site_policies.conf
printf '[voice]\nllm_cmd=python3 %s/tests/fake_llm.py\ntts_on=0\n' "$ROOT" > $H/.config/acds_voice/settings.ini
Xvfb $D -screen 0 1400x1100x24 >/dev/null 2>&1 & XP=$!
python3 tests/gui/srv.py $PORT $T/posts.log & SP=$!
sleep 1
env DISPLAY=$D HOME=$H XDG_CONFIG_HOME=$H/.config XDG_DATA_HOME=$H/.local/share XDG_CACHE_HOME=$H/.cache XDG_RUNTIME_DIR=$T/run GSETTINGS_BACKEND=memory WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 ./acds_browser_v16 >$T/browser.log 2>&1 & BP=$!
python3 -I tests/gui/gui_smoke.py $T/run/acds_browser_ai.sock $PORT $T/posts.log; RC=$?
[ -n "${KEEP:-}" ] && cat $T/browser.log | head -20
kill $BP $SP $XP 2>/dev/null; wait 2>/dev/null; rm -rf "$T"; exit $RC
