#!/bin/sh
# Engine tests: static scanner, vault, Ghidra pipeline. Ghidra cases run only when GHIDRA_INSTALL_DIR is set.
set -u
cd "$(dirname "$0")/.."
T=$(mktemp -d); export XDG_CONFIG_HOME=$T/cfg XDG_DATA_HOME=$T/data AV_VAULT_DIR=$T/vaults XDG_RUNTIME_DIR=$T/run
mkdir -p $XDG_RUNTIME_DIR; chmod 700 $XDG_RUNTIME_DIR
export ACDS_SCRIPTS=$PWD/scripts
PASS=0; FAIL=0
ok()  { PASS=$((PASS+1)); echo "PASS $1"; }
bad() { FAIL=$((FAIL+1)); echo "FAIL $1"; }
S=$T/samples; mkdir -p $S
python3 -I - "$S" <<'PY'
import sys,struct,zlib,os
d=sys.argv[1]
jpg=bytes.fromhex('ffd8ffe000104a46494600010100000100010000ffdb004300')+bytes([8]*64)+bytes.fromhex('ffc0000b080001000101011100ffc4001400010000000000000000000000000000000000ffda0008010100003f00d2cf20ffd9')
def ch(t,x): return struct.pack('>I',len(x))+t+x+struct.pack('>I',zlib.crc32(t+x))
png=b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',1,1,8,0,0,0,0))+ch(b'IDAT',zlib.compress(b'\0\0'))+ch(b'IEND',b'')
w=lambda n,b:open(os.path.join(d,n),'wb').write(b)
w('clean.jpg',jpg); w('real.png',png)
w('x.png',png+b'<?php system($_GET[1]); ?>'+b'A'*100)
w('page.html',b'<html><body><script>document.write(1)</script></body></html>')
w('evil.html',b'<html><script>eval(unescape("%61"));atob("QQ==")</script><iframe src=x></iframe></html>')
w('notes.txt',b'just notes\n')
w('invoice.pdf.exe',b'MZ'+b'\0'*58+struct.pack('<I',0x80)+b'\0'*64+b'PE\0\0'+b'\0'*200)
w('doc.pdf',b'%PDF-1.4\n1 0 obj<</OpenAction<</S/JavaScript/JS(app.alert(1))>>>>endobj\n%%EOF')
w('empty.bin',b'')
# zip with a zip-slip entry and a double extension
import zipfile
z=zipfile.ZipFile(os.path.join(d,'bundle.zip'),'w'); z.writestr('../../evil.sh','x'); z.writestr('photo.jpg.exe','MZ'); z.writestr('ok.txt','hi'); z.close()
PY
cat > $S/bad.c <<'C'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void greet(char *n){ char b[32]; strcpy(b,n); printf("hi %s\n",b); }
void run(char *c){ char cmd[64]; sprintf(cmd,"echo %s",c); system(cmd); }
int main(int argc,char**argv){ char l[16]; if(argc>1){greet(argv[1]);run(argv[1]);} gets(l); return 0; }
C
cat > $S/good.c <<'C'
#include <stdio.h>
int main(void){ puts("hello"); return 0; }
C
if command -v gcc >/dev/null; then
  gcc -O0 -fno-stack-protector -w $S/bad.c -o $S/bad.elf 2>/dev/null; gcc -O1 $S/good.c -o $S/good.elf
  cp $S/bad.elf $S/holiday.jpg
  python3 -I -c "
import sys;d=sys.argv[1]
j=open(d+'/clean.jpg','rb').read();e=open(d+'/bad.elf','rb').read()
open(d+'/cat.jpg','wb').write(j+e)" $S
fi

want() { # file expected-verdict [extra av_cli args]
  f=$1; exp=$2; shift 2
  out=$(./av_cli "$@" "$S/$f" 2>&1); rc=$?
  v=$(printf '%s\n' "$out" | sed -n 's/^RESULT \([A-Z]*\) .*/\1/p')
  if [ "$v" = "$exp" ]; then ok "$f -> $exp"; else bad "$f expected $exp got '$v'"; printf '%s\n' "$out" | tail -5; fi
}
has() { # file pattern [args]: finding text present
  f=$1; p=$2; shift 2
  out=$(./av_cli "$@" "$S/$f" 2>&1)
  printf '%s\n' "$out" | grep -q "$p" && ok "$f finding: $p" || bad "$f missing finding: $p"
}
N="--no-ghidra"
want clean.jpg CLEAN $N;           want real.png CLEAN $N;           want notes.txt CLEAN $N
want page.html INFO $N;            want evil.html SUSPICIOUS $N;     want doc.pdf SUSPICIOUS $N
want x.png DANGEROUS $N;           want invoice.pdf.exe DANGEROUS $N;  want bundle.zip DANGEROUS $N
want empty.bin SUSPICIOUS $N
has x.png "extra data follow the end of the image" $N
has x.png "Code-like text found inside a PNG" $N
has bundle.zip "zip-slip" $N
has bundle.zip "double extension" $N
has doc.pdf "OpenAction" $N
has evil.html "unescape" $N
if [ -f $S/holiday.jpg ]; then
  has holiday.jpg "named as JPEG image but its content is ELF" $N
  has cat.jpg "Embedded ELF executable at offset" $N
  # an executable with no Ghidra must never be reported clean
  want good.elf UNINSPECTED $N
  # sandbox refusal path
  out=$(env PATH=/nonexistent:/usr/bin ./av_cli "$S/good.elf" 2>&1); :
fi
if [ -n "${GHIDRA_INSTALL_DIR:-}" ] && [ -f $S/bad.elf ]; then
  want bad.elf DANGEROUS;  has bad.elf "Unbounded gets()"; has bad.elf "classic exploitable pattern"; has bad.elf "decompiled greet"
  want good.elf INFO
  want holiday.jpg DANGEROUS; has holiday.jpg "Ghidra \[file\]"
  want cat.jpg DANGEROUS;  has cat.jpg "Ghidra \[embedded"
  want notes.txt CLEAN
else echo "SKIP Ghidra cases (set GHIDRA_INSTALL_DIR)"; fi

# vault container
V=$(ls -t $T/vaults/*.avault | head -1)
if ASAN_OPTIONS=detect_leaks=0 ./test_vault "$V" > $T/tv.out 2>&1 && grep -q "ALL PASSED" $T/tv.out; then ok "vault container (lock, tamper, export, round trip)"; else bad "vault container"; cat $T/tv.out | tail; fi
# no plaintext left behind in staging
if [ -z "$(find $XDG_RUNTIME_DIR -name '*.part' 2>/dev/null)" ]; then ok "no plaintext staging files left"; else bad "staging leftovers: $(find $XDG_RUNTIME_DIR -name "*.part")"; fi
# login vault engine (66 checks) and voice module (25 checks, needs a display: xvfb-run is used when DISPLAY is unset)
if ASAN_OPTIONS=detect_leaks=0 ./test_cred > $T/tc.out 2>&1 && grep -q " 0 failed" $T/tc.out; then ok "login vault engine ($(grep -o '[0-9]* passed' $T/tc.out))"; else bad "login vault engine"; tail $T/tc.out; fi
mkdir -p $T/vcfg/acds_voice; printf '[voice]\nllm_cmd=python3 %s/tests/fake_llm.py\ntts_on=0\n' "$PWD" > $T/vcfg/acds_voice/settings.ini
if [ -x ./test_voice ]; then
  RUN=""; [ -z "${DISPLAY:-}" ] && command -v xvfb-run >/dev/null && RUN="xvfb-run -a"
  if [ -n "${DISPLAY:-}" ] || [ -n "$RUN" ]; then
    if XDG_CONFIG_HOME=$T/vcfg ASAN_OPTIONS=detect_leaks=0 timeout 120 $RUN ./test_voice > $T/tvo.out 2>&1 && grep -q " 0 failed" $T/tvo.out; then ok "voice module ($(grep -o '[0-9]* passed' $T/tvo.out))"; else bad "voice module"; tail $T/tvo.out; fi
  else echo "SKIP voice module (no display / xvfb-run)"; fi
else echo "SKIP voice module (run: make test_voice)"; fi
echo "== $PASS passed, $FAIL failed =="
rm -rf "$T"
[ $FAIL -eq 0 ]
