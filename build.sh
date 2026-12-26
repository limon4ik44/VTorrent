set -e
VER=${VER:-$(cat version.txt)}
python3 - "$VER" <<'PY'
import sys,json
n=open('notes.txt',encoding='utf8').read().strip()
import re
m=re.match(r'<!--v([0-9.]+)-->\s*',n)
name=m.group(1) if m else ''
n=n[m.end():] if m else n
open('build_info.h','w',encoding='utf8').write('#define APP_VERSION %d\n#define APP_NOTES L%s\n'%(int(sys.argv[1]),json.dumps(n,ensure_ascii=False))+'#define APP_VNAME L%s\n'%json.dumps(name)+'#define APP_NOTES_EN L%s\n'%json.dumps(open('notes_en.txt',encoding='utf8').read().strip()))
PY
python3 -m ziglang rc app.rc app.res
python3 -m ziglang c++ -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows main.cpp app.res -o New.exe -lwinhttp -lshell32 -lole32 -luuid -lcomdlg32 -ldwmapi -lgdi32 -luser32 -ladvapi32 -lgdiplus -lwinmm -lmsimg32 -lmfplay -lmfuuid -lmfplat -lpropsys -lbcrypt
mv New.exe Loader.exe
makensis -V2 -INPUTCHARSET UTF8 setup.nsi
python3 -m ziglang rc setup_ui.rc setup_ui.res
python3 -m ziglang c++ -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows setup_ui.cpp setup_ui.res -o VTorrentSetup.exe -lshell32 -lole32 -luuid -ldwmapi -lgdi32 -luser32 -lgdiplus
rm -f VTorrentSetup.zip; python3 -m zipfile -c VTorrentSetup.zip VTorrentSetup.exe; ls -l --time-style=+%T Loader.exe VTorrentSetup.zip
